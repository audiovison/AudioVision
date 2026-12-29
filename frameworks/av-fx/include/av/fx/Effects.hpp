#pragma once

#include "av/core/Result.hpp"
#include "av/dsp/Biquad.hpp"
#include "av/dsp/DelayLine.hpp"
#include "av/dsp/SmoothedValue.hpp"
#include "av/mixer/Mixer.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>

// Built-in effects. Each one is an av::mixer::Insert, so it can be placed in a strip's insert slot.
//
// Threading contract (applies to every effect here):
//   * Parameter setters run on one or more control threads (never the audio thread). They validate
//     their input, do all coefficient design there, and publish the result to the audio thread
//     through a lock-free latest-value slot. Control threads serialise on an internal mutex, which
//     the audio thread never takes.
//   * process() runs on the audio thread. It does no allocation, no locking, no file or console
//     I/O, and no coefficient design. It picks up parameter changes at the start of the block.
//   * reset() may be called from any thread. It only sets a flag; the audio thread clears the
//     filter or delay state at the start of its next process() call. Calling reset() while the
//     engine is stopped is therefore also safe.
//   * band(), gain_db() and similar getters may be called from any non-audio thread.
//
// Stereo effects process interleaved stereo buffers in place. Any other channel layout, and empty
// buffers, pass through unchanged.
//
// Click-free changes: EQ bands and filters crossfade from the old coefficients to the new ones over
// 10 ms, so a parameter change does not cause a step in the output. Gain uses a 10 ms ramp.
// Delay time changes take effect immediately (see the limits in docs/reports/M09-report.md).

namespace av::fx {

inline constexpr float kMinGainDb = -60.0f; // at or below this the gain is silence
inline constexpr float kMaxGainDb = 12.0f;
inline constexpr std::size_t kEqBands = 4;
inline constexpr float kMaxDelayMs = 2000.0f;
inline constexpr float kMaxFeedback = 0.95f;
inline constexpr std::uint32_t kMinSampleRate = 8000;
inline constexpr std::uint32_t kMaxSampleRate = 384000;

namespace detail {

// Single-writer, single-reader latest-value slot (a triple buffer). The control side publishes a
// whole value; the audio side calls refresh() once per block and reads current(). Neither side
// blocks, and the writer never touches the slot the reader is using. T must be trivially copyable.
// The control side must serialise its publish() calls.
template <class T> class LatestValue {
public:
    void publish(const T& value) noexcept {
        slots_[write_] = value;
        write_ = middle_.exchange(static_cast<std::uint8_t>(write_ | kDirty),
                                  std::memory_order_acq_rel) &
                 kIndex;
    }

    // Audio side. Returns true when a value was published since the previous call.
    bool refresh() noexcept {
        if ((middle_.load(std::memory_order_acquire) & kDirty) == 0) {
            return false;
        }
        read_ = middle_.exchange(read_, std::memory_order_acq_rel) & kIndex;
        return true;
    }

    [[nodiscard]] const T& current() const noexcept { return slots_[read_]; }

private:
    static constexpr std::uint8_t kDirty = 4;
    static constexpr std::uint8_t kIndex = 3;

    T slots_[3]{};
    std::atomic<std::uint8_t> middle_{2};
    std::uint8_t write_ = 0; // control side
    std::uint8_t read_ = 1;  // audio side
};

// One biquad whose coefficients can change without a click. set_coefficients() keeps the filter
// state and starts a crossfade over `length` samples. The old filter (a copy of the state at the
// switch) and the new filter both run on the input, and their outputs are blended linearly.
//
// If a second change arrives during a crossfade, the output so far is not a single filter, so the
// new crossfade starts from the last audible sample: an offset decays to zero over the fade. The
// output therefore stays continuous, whatever the rate of parameter changes.
// Audio thread only.
class CrossfadeBiquad {
public:
    void load(const av::dsp::Biquad::Coefficients& c) noexcept {
        current_.set_coefficients(c);
        remaining_ = 0;
        pending_offset_ = false;
        offset_ = 0.0f;
        last_out_ = 0.0f;
    }

    void set_coefficients(const av::dsp::Biquad::Coefficients& c, std::uint32_t length) noexcept {
        if (c == current_.coefficients()) {
            return;
        }
        pending_offset_ = remaining_ > 0;
        previous_ = current_;
        current_.set_coefficients(c);
        remaining_ = length;
        length_ = length;
    }

    [[nodiscard]] float process(float x) noexcept {
        const float y = current_.process(x);
        if (remaining_ == 0) {
            last_out_ = y;
            return y;
        }
        const float previous = previous_.process(x);
        if (pending_offset_) {
            offset_ = last_out_ - previous;
            pending_offset_ = false;
        }
        --remaining_;
        const float t = 1.0f - static_cast<float>(remaining_) / static_cast<float>(length_);
        const float out = previous + (y - previous) * t + offset_ * (1.0f - t);
        last_out_ = out;
        return out;
    }

    void reset() noexcept {
        current_.reset();
        previous_.reset();
        remaining_ = 0;
        pending_offset_ = false;
        offset_ = 0.0f;
        last_out_ = 0.0f;
    }

private:
    av::dsp::Biquad current_;
    av::dsp::Biquad previous_;
    std::uint32_t remaining_ = 0;
    std::uint32_t length_ = 1;
    bool pending_offset_ = false;
    float offset_ = 0.0f;
    float last_out_ = 0.0f;
};

} // namespace detail

// Linear gain with a -60 dB floor, smoothed over 10 ms.
class GainEffect final : public av::mixer::Insert {
public:
    explicit GainEffect(std::uint32_t sample_rate);

    av::core::Status set_gain_db(float gain_db); // -60..12
    [[nodiscard]] float gain_db() const noexcept {
        return gain_db_.load(std::memory_order_relaxed);
    }

    void process(av::audio::AudioBufferView stereo,
                 const av::audio::TransportInfo& transport) noexcept override;

private:
    std::atomic<float> gain_db_{0.0f};
    // The dB-to-linear conversion is done once in set_gain_db(), not in process().
    std::atomic<float> linear_{1.0f};
    // Audio thread only.
    av::dsp::SmoothedValue gain_;
};

enum class BandType : std::uint8_t { Off, Peak, LowShelf, HighShelf };

struct BandSettings {
    BandType type = BandType::Off;
    float frequency = 1000.0f; // 20 Hz up to 45 % of the sample rate
    // Peak: Q in 0.1..18. Shelves: slope in 0.1..1. Other types ignore it, but it is still checked.
    float q = 1.0f;
    float gain_db = 0.0f; // -24..24 (peak and shelves)
};

// Parametric EQ with kEqBands bands, processed in order. Bands are RBJ biquads.
class EqEffect final : public av::mixer::Insert {
public:
    explicit EqEffect(std::uint32_t sample_rate);

    av::core::Status set_band(std::size_t index, BandSettings settings);
    [[nodiscard]] BandSettings band(std::size_t index) const;

    void process(av::audio::AudioBufferView stereo,
                 const av::audio::TransportInfo& transport) noexcept override;
    void reset() noexcept;

private:
    struct Snapshot {
        std::array<av::dsp::Biquad::Coefficients, kEqBands> bands{};
    };

    double sample_rate_;
    std::uint32_t crossfade_samples_;
    mutable std::mutex control_mutex_;
    std::array<BandSettings, kEqBands> settings_{};                  // guarded by control_mutex_
    std::array<av::dsp::Biquad::Coefficients, kEqBands> designed_{}; // guarded by control_mutex_
    detail::LatestValue<Snapshot> snapshot_;
    std::atomic<bool> reset_requested_{false};
    // Audio thread only.
    std::array<std::array<detail::CrossfadeBiquad, 2>, kEqBands> filters_{};
};

enum class FilterType : std::uint8_t { Lowpass, Highpass };

// Second-order lowpass or highpass (RBJ), 20 Hz up to 45 % of the sample rate, Q 0.1..18.
class FilterEffect final : public av::mixer::Insert {
public:
    explicit FilterEffect(std::uint32_t sample_rate);

    av::core::Status set_type(FilterType type);
    av::core::Status set_cutoff(float frequency);
    av::core::Status set_resonance(float q);

    void process(av::audio::AudioBufferView stereo,
                 const av::audio::TransportInfo& transport) noexcept override;
    void reset() noexcept;

private:
    struct Snapshot {
        av::dsp::Biquad::Coefficients coefficients{};
    };

    av::dsp::Biquad::Coefficients publish_locked(); // control mutex held

    double sample_rate_;
    std::uint32_t crossfade_samples_;
    mutable std::mutex control_mutex_;
    FilterType type_ = FilterType::Lowpass; // guarded by control_mutex_
    float cutoff_ = 1000.0f;                // guarded by control_mutex_
    float q_ = 0.707f;                      // guarded by control_mutex_
    detail::LatestValue<Snapshot> snapshot_;
    std::atomic<bool> reset_requested_{false};
    // Audio thread only.
    std::array<detail::CrossfadeBiquad, 2> filters_{};
};

// Stereo delay with feedback and dry/wet mix. The delay is at least one sample.
class DelayEffect final : public av::mixer::Insert {
public:
    // Allocates the delay buffers here, for up to max_ms milliseconds.
    // Throws std::invalid_argument when sample_rate is outside 8000..384000 Hz, or max_ms is not
    // finite or is outside 1..2000 ms. Construction is not a real-time operation.
    DelayEffect(std::uint32_t sample_rate, float max_ms);

    av::core::Status set_time_ms(float ms);        // 0 .. max_time_ms()
    av::core::Status set_feedback(float feedback); // 0..0.95
    av::core::Status set_mix(float mix);           // 0 dry .. 1 wet

    // The largest delay the buffer holds, rounded down to a float so that it can be passed back to
    // set_time_ms().
    [[nodiscard]] float max_time_ms() const noexcept;

    void process(av::audio::AudioBufferView stereo,
                 const av::audio::TransportInfo& transport) noexcept override;
    void reset() noexcept;

private:
    std::uint32_t sample_rate_;
    std::size_t max_delay_samples_; // largest delay in samples; buffers hold one more
    std::atomic<float> time_ms_{250.0f};
    std::atomic<float> feedback_{0.3f};
    std::atomic<float> mix_{0.3f};
    std::atomic<bool> reset_requested_{false};
    // Audio thread only.
    av::dsp::DelayLine left_;
    av::dsp::DelayLine right_;
};

} // namespace av::fx

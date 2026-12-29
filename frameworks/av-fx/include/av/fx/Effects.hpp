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

// Built-in effects. Each one is an av::mixer::Insert, so it can be placed in a strip's insert slot.
//
// All effects process stereo buffers in place. Any other channel layout passes through unchanged.
// Parameter setters validate their input, may be called from the UI thread, and take effect at
// the next block. process() does not allocate.
//
// Known limit: a setter that changes several fields of one filter band (for example type and
// frequency together) can be seen half-applied for one block if the audio thread reads in between.
// The result is a single odd block, not a crash.

namespace av::fx {

inline constexpr float kMinGainDb = -60.0f; // at or below this the gain is silence
inline constexpr float kMaxGainDb = 12.0f;
inline constexpr std::size_t kEqBands = 4;
inline constexpr float kMaxDelayMs = 2000.0f;
inline constexpr float kMaxFeedback = 0.95f;

// Linear gain with a -60 dB floor.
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
    av::dsp::SmoothedValue gain_;
};

enum class BandType : std::uint8_t { Off, Peak, LowShelf, HighShelf };

struct BandSettings {
    BandType type = BandType::Off;
    float frequency = 1000.0f; // 20 Hz up to 45 % of the sample rate
    float q = 1.0f; // peak: Q in 0.1..18. Shelves: slope in 0.1..1 (larger values are clamped)
    float gain_db = 0.0f; // -24..24
};

// Parametric EQ with up to kEqBands bands, processed in order. Bands are RBJ biquads.
class EqEffect final : public av::mixer::Insert {
public:
    explicit EqEffect(std::uint32_t sample_rate);

    av::core::Status set_band(std::size_t index, BandSettings settings);
    [[nodiscard]] BandSettings band(std::size_t index) const noexcept;

    void process(av::audio::AudioBufferView stereo,
                 const av::audio::TransportInfo& transport) noexcept override;
    void reset() noexcept;

private:
    struct BandParams {
        std::atomic<std::uint8_t> type{0};
        std::atomic<float> frequency{1000.0f};
        std::atomic<float> q{1.0f};
        std::atomic<float> gain_db{0.0f};
    };

    void reconfigure() noexcept;

    double sample_rate_;
    std::array<BandParams, kEqBands> params_{};
    std::atomic<std::uint32_t> revision_{0};
    // Audio thread only.
    std::uint32_t applied_revision_ = 0;
    std::array<bool, kEqBands> active_{};
    std::array<std::array<av::dsp::Biquad, 2>, kEqBands> filters_{};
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
    void reconfigure() noexcept;

    double sample_rate_;
    std::atomic<std::uint8_t> type_{0};
    std::atomic<float> cutoff_{1000.0f};
    std::atomic<float> q_{0.707f};
    std::atomic<std::uint32_t> revision_{0};
    // Audio thread only.
    std::uint32_t applied_revision_ = 0;
    std::array<av::dsp::Biquad, 2> filters_{};
};

// Stereo delay with feedback and dry/wet mix. The delay is at least one sample.
class DelayEffect final : public av::mixer::Insert {
public:
    // The delay buffer is allocated here, for up to max_ms milliseconds (1..2000).
    DelayEffect(std::uint32_t sample_rate, float max_ms);

    av::core::Status set_time_ms(float ms);        // 0..max_ms
    av::core::Status set_feedback(float feedback); // 0..0.95
    av::core::Status set_mix(float mix);           // 0 dry .. 1 wet

    void process(av::audio::AudioBufferView stereo,
                 const av::audio::TransportInfo& transport) noexcept override;
    void reset() noexcept;

private:
    std::uint32_t sample_rate_;
    std::size_t max_samples_;
    std::atomic<float> time_ms_{250.0f};
    std::atomic<float> feedback_{0.3f};
    std::atomic<float> mix_{0.3f};
    // Audio thread only.
    av::dsp::DelayLine left_;
    av::dsp::DelayLine right_;
};

} // namespace av::fx

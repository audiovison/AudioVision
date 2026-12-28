#pragma once

#include "av/audio/AudioBuffer.hpp"
#include "av/audio/AudioProcessor.hpp"
#include "av/core/Result.hpp"
#include "av/dsp/Meter.hpp"
#include "av/dsp/SmoothedValue.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

// Stereo mixer: channel strips, groups, aux buses (sends and returns) and a master bus.
//
//   strip input -> inserts -> gain and pan -> post-fader sends -> group (or master)
//   group -> master;  aux bus -> master;  master gain -> output
//
// Threading: parameters are atomics, so the UI thread can set them while the audio thread calls
// process(). Smoothed gains and pan are audio-thread state. Inserts are non-owning: the caller owns
// each Insert and must keep it alive while it is assigned and until it is cleared (set to nullptr)
// and the audio thread has processed a block after that.
//
// Real-time: process() does not allocate. All buffers are allocated in create().

namespace av::mixer {

inline constexpr std::size_t kMaxStrips = 32;
inline constexpr std::size_t kMaxGroups = 8;
inline constexpr std::size_t kAuxBuses = 2;
inline constexpr std::size_t kInsertSlots = 4;
inline constexpr float kMaxLevel =
    4.0f; // linear gain limit for strips, groups, aux and master (+12 dB)

// A processor inserted in a strip. It processes stereo in place, before the fader.
class Insert {
public:
    Insert() = default;
    Insert(const Insert&) = delete;
    Insert& operator=(const Insert&) = delete;
    virtual ~Insert() = default;

    virtual void process(av::audio::AudioBufferView stereo,
                         const av::audio::TransportInfo& transport) noexcept = 0;
};

struct PanGains {
    float left = 1.0f;
    float right = 1.0f;
};

// Constant-power pan law for mono inputs. pan in [-1, 1]. Centre is -3 dB on each side.
[[nodiscard]] PanGains constant_power_pan(float pan) noexcept;
// Balance for stereo inputs. Pan above 0 attenuates the left channel, pan below 0 attenuates the
// right.
[[nodiscard]] PanGains stereo_balance(float pan) noexcept;

class Mixer {
public:
    [[nodiscard]] static av::core::Result<std::unique_ptr<Mixer>> create(std::uint32_t sample_rate,
                                                                         std::size_t strips,
                                                                         std::size_t groups,
                                                                         std::size_t max_frames);
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;
    ~Mixer();

    [[nodiscard]] std::size_t strip_count() const noexcept { return strips_; }
    [[nodiscard]] std::size_t group_count() const noexcept { return groups_; }

    // Setters validate their index and value. Group -1 means the master bus.
    av::core::Status set_strip_gain(std::size_t strip, float gain);
    av::core::Status set_strip_pan(std::size_t strip, float pan);
    av::core::Status set_strip_mute(std::size_t strip, bool muted);
    av::core::Status set_strip_solo(std::size_t strip, bool soloed);
    av::core::Status set_strip_send(std::size_t strip, std::size_t aux, float level);
    av::core::Status set_strip_group(std::size_t strip, int group);
    av::core::Status set_strip_insert(std::size_t strip, std::size_t slot, Insert* insert);
    av::core::Status set_group_gain(std::size_t group, float gain);
    av::core::Status set_group_mute(std::size_t group, bool muted);
    av::core::Status set_aux_gain(std::size_t aux, float gain);
    av::core::Status set_aux_mute(std::size_t aux, bool muted);
    av::core::Status set_master_gain(float gain);
    av::core::Status set_master_mute(bool muted);

    [[nodiscard]] float strip_gain(std::size_t strip) const noexcept;
    [[nodiscard]] float strip_pan(std::size_t strip) const noexcept;
    [[nodiscard]] bool strip_muted(std::size_t strip) const noexcept;
    [[nodiscard]] bool strip_soloed(std::size_t strip) const noexcept;
    [[nodiscard]] float strip_send(std::size_t strip, std::size_t aux) const noexcept;
    [[nodiscard]] int strip_group(std::size_t strip) const noexcept;
    [[nodiscard]] float master_gain() const noexcept;

    // Peak of the last processed block, after the fader (strips) or the master gain (master).
    [[nodiscard]] float strip_peak(std::size_t strip) const noexcept;
    [[nodiscard]] float master_peak() const noexcept;

    // strip_inputs[i] feeds strip i. Mono (1 channel) or stereo (2 channels) inputs are accepted;
    // a missing or empty input is silent. `output` must be stereo with at most max_frames frames.
    void process(av::audio::AudioBufferView output,
                 std::span<const av::audio::ConstAudioBufferView> strip_inputs,
                 const av::audio::TransportInfo& transport) noexcept;

private:
    struct BusParams {
        std::atomic<float> gain{1.0f};
        std::atomic<bool> mute{false};
    };
    struct StripParams {
        std::atomic<float> gain{1.0f};
        std::atomic<float> pan{0.0f};
        std::atomic<bool> mute{false};
        std::atomic<bool> solo{false};
        std::atomic<int> group{-1};
        std::array<std::atomic<float>, kAuxBuses> sends{};
        std::array<std::atomic<Insert*>, kInsertSlots> inserts{};
        std::atomic<float> peak{0.0f};
    };
    struct StripState {
        av::dsp::SmoothedValue gain;
        av::dsp::SmoothedValue pan_left;
        av::dsp::SmoothedValue pan_right;
        av::dsp::LevelMeter meter;
    };

    Mixer(std::uint32_t sample_rate, std::size_t strips, std::size_t groups,
          std::size_t max_frames);

    [[nodiscard]] bool any_solo() const noexcept;
    float* group_buffer(std::size_t group) noexcept;
    float* aux_buffer(std::size_t aux) noexcept;

    std::size_t strips_;
    std::size_t groups_;
    std::size_t max_frames_;

    std::unique_ptr<StripParams[]> strip_params_;
    std::unique_ptr<BusParams[]> group_params_;
    std::array<BusParams, kAuxBuses> aux_params_{};
    BusParams master_params_{};
    std::atomic<float> master_peak_{0.0f};

    std::vector<StripState> strip_state_;
    av::dsp::SmoothedValue master_gain_;

    std::vector<float> strip_scratch_; // stereo, reused for every strip
    std::vector<float> group_buffers_; // stereo per group
    std::vector<float> aux_buffers_;   // stereo per aux bus
    std::vector<float> master_buffer_; // stereo
};

} // namespace av::mixer

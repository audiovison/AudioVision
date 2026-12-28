#pragma once

#include "av/audio/AudioProcessor.hpp"
#include "av/core/Memory.hpp"

#include <atomic>
#include <cstddef>

namespace av::audio {

// Playback processor: a sine tone on every channel. Used for tests and as a signal source.
class ToneGenerator final : public AudioProcessor {
public:
    ToneGenerator(double frequency_hz, double sample_rate, float amplitude = 0.2f);

    void process(AudioBufferView output, ConstAudioBufferView input,
                 const TransportInfo& transport) noexcept override;

private:
    double phase_ = 0.0;
    double increment_;
    float amplitude_;
};

// Capture processor: copies recorded frames into a buffer allocated at construction.
// When the buffer is full, extra frames are dropped and overflowed() becomes true.
//
// frames_recorded() and overflowed() may be read from any thread. data() is only meaningful
// after the engine has stopped, because the audio thread writes to it while running.
class CaptureBuffer final : public AudioProcessor {
public:
    CaptureBuffer(std::size_t capacity_frames, std::size_t channels);

    void process(AudioBufferView output, ConstAudioBufferView input,
                 const TransportInfo& transport) noexcept override;

    [[nodiscard]] std::size_t frames_recorded() const noexcept {
        return frames_recorded_.load(std::memory_order_acquire);
    }
    [[nodiscard]] bool overflowed() const noexcept {
        return overflowed_.load(std::memory_order_acquire);
    }
    [[nodiscard]] const float* data() const noexcept { return storage_.data(); }
    [[nodiscard]] std::size_t channels() const noexcept { return channels_; }

private:
    av::core::AlignedBuffer<float> storage_;
    std::size_t channels_;
    std::size_t capacity_frames_;
    std::atomic<std::size_t> frames_recorded_{0};
    std::atomic<bool> overflowed_{false};
};

} // namespace av::audio

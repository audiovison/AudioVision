#include "av/audio/Processors.hpp"

#include <algorithm>
#include <cmath>

namespace av::audio {

namespace {
constexpr double kTwoPi = 6.283185307179586476925286766559;
} // namespace

ToneGenerator::ToneGenerator(double frequency_hz, double sample_rate, float amplitude)
    : increment_(kTwoPi * frequency_hz / sample_rate), amplitude_(amplitude) {}

void ToneGenerator::process(AudioBufferView output, ConstAudioBufferView /*input*/,
                            const TransportInfo& /*transport*/) noexcept {
    if (output.empty()) {
        return;
    }
    for (std::size_t frame = 0; frame < output.frames; ++frame) {
        const float sample = amplitude_ * static_cast<float>(std::sin(phase_));
        for (std::size_t channel = 0; channel < output.channels; ++channel) {
            output.data[frame * output.channels + channel] = sample;
        }
        phase_ += increment_;
        if (phase_ >= kTwoPi) {
            phase_ -= kTwoPi;
        }
    }
}

CaptureBuffer::CaptureBuffer(std::size_t capacity_frames, std::size_t channels)
    : storage_(capacity_frames * channels), channels_(channels), capacity_frames_(capacity_frames) {
}

void CaptureBuffer::process(AudioBufferView /*output*/, ConstAudioBufferView input,
                            const TransportInfo& /*transport*/) noexcept {
    if (input.empty() || input.channels != channels_) {
        return;
    }
    const std::size_t recorded = frames_recorded_.load(std::memory_order_relaxed);
    const std::size_t space = capacity_frames_ > recorded ? capacity_frames_ - recorded : 0;
    const std::size_t count = std::min(space, input.frames);

    std::copy_n(input.data, count * channels_, storage_.data() + recorded * channels_);
    frames_recorded_.store(recorded + count, std::memory_order_release);
    if (count < input.frames) {
        overflowed_.store(true, std::memory_order_release);
    }
}

} // namespace av::audio

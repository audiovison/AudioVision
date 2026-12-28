#pragma once

#include <cstddef>

namespace av::audio {

// Non-owning views over interleaved Float32 samples.
// Sample for frame f and channel c is data[f * channels + c].

struct AudioBufferView {
    float* data = nullptr;
    std::size_t channels = 0;
    std::size_t frames = 0;

    [[nodiscard]] bool empty() const noexcept {
        return data == nullptr || channels == 0 || frames == 0;
    }
};

struct ConstAudioBufferView {
    const float* data = nullptr;
    std::size_t channels = 0;
    std::size_t frames = 0;

    [[nodiscard]] bool empty() const noexcept {
        return data == nullptr || channels == 0 || frames == 0;
    }
};

} // namespace av::audio

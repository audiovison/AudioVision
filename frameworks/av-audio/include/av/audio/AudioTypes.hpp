#pragma once

#include "av/core/Result.hpp"

#include <cstdint>
#include <string>
#include <string_view>

namespace av::audio {

enum class Direction : std::uint8_t {
    Output,
    Input,
};

enum class SampleFormat : std::uint8_t {
    Float32,
    Int16,
    Int32,
};

// Requested or negotiated stream parameters.
struct StreamConfig {
    std::uint32_t sample_rate = 48000;
    std::uint16_t channels = 2;
    std::uint32_t buffer_frames = 256; // period size in frames
    SampleFormat format = SampleFormat::Float32;
};

// Describes one device as reported by a backend.
struct DeviceInfo {
    std::string backend; // backend name, for example "ALSA" or "Null"
    std::string id;      // stable identifier passed back to open(), for example "default"
    std::string name;    // human-readable name
    bool is_default = false;
    std::uint16_t max_output_channels = 0; // 0 means the device has no output
    std::uint16_t max_input_channels = 0;  // 0 means the device has no input

    [[nodiscard]] bool supports(Direction direction) const noexcept {
        return direction == Direction::Output ? max_output_channels > 0 : max_input_channels > 0;
    }
};

[[nodiscard]] std::string_view to_string(Direction direction) noexcept;
[[nodiscard]] std::string_view to_string(SampleFormat format) noexcept;

// Checks the stream parameters against the supported ranges (see docs/audio/device-framework.md).
[[nodiscard]] av::core::Status validate(const StreamConfig& config);

} // namespace av::audio

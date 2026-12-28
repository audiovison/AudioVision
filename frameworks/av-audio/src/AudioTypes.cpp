#include "av/audio/AudioTypes.hpp"

#include <string>

namespace av::audio {

std::string_view to_string(Direction direction) noexcept {
    switch (direction) {
    case Direction::Output:
        return "Output";
    case Direction::Input:
        return "Input";
    }
    return "Unknown";
}

std::string_view to_string(SampleFormat format) noexcept {
    switch (format) {
    case SampleFormat::Float32:
        return "Float32";
    case SampleFormat::Int16:
        return "Int16";
    case SampleFormat::Int32:
        return "Int32";
    }
    return "Unknown";
}

av::core::Status validate(const StreamConfig& config) {
    using av::core::Error;
    using av::core::ErrorCode;

    if (config.sample_rate < 8000 || config.sample_rate > 384000) {
        return Error{ErrorCode::OutOfRange, "sample rate must be between 8000 and 384000 Hz, got " +
                                                std::to_string(config.sample_rate)};
    }
    if (config.channels < 1 || config.channels > 32) {
        return Error{ErrorCode::OutOfRange, "channel count must be between 1 and 32, got " +
                                                std::to_string(config.channels)};
    }
    if (config.buffer_frames < 32 || config.buffer_frames > 2048) {
        return Error{ErrorCode::OutOfRange, "buffer size must be between 32 and 2048 frames, got " +
                                                std::to_string(config.buffer_frames)};
    }
    switch (config.format) {
    case SampleFormat::Float32:
    case SampleFormat::Int16:
    case SampleFormat::Int32:
        break;
    default:
        return Error{ErrorCode::InvalidArgument, "unknown sample format"};
    }
    return std::monostate{};
}

} // namespace av::audio

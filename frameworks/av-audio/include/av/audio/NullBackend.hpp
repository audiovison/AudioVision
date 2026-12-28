#pragma once

#include "av/audio/AudioBackend.hpp"

namespace av::audio {

// A backend with one silent device that accepts every valid configuration.
// It is used by tests, headless CI and as the last-resort device on platforms without hardware.
class NullBackend final : public AudioBackend {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "Null"; }
    [[nodiscard]] av::core::Result<std::vector<DeviceInfo>> enumerate() override;
    [[nodiscard]] av::core::Result<std::unique_ptr<AudioDevice>>
    open(std::string_view device_id, Direction direction, const StreamConfig& requested) override;

    static constexpr std::string_view kDeviceId = "null";
};

} // namespace av::audio

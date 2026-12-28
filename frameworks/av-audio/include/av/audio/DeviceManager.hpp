#pragma once

#include "av/audio/AudioBackend.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace av::audio {

// Owns the available backends and provides discovery and device selection for the application.
//
// Threading: control thread only.
class DeviceManager {
public:
    void add_backend(std::unique_ptr<AudioBackend> backend);

    [[nodiscard]] std::size_t backend_count() const noexcept { return backends_.size(); }

    // Lists devices from all backends. A backend that fails is logged as a warning and skipped,
    // so one broken API does not hide the others.
    [[nodiscard]] std::vector<DeviceInfo> enumerate() const;

    // Opens a device chosen by backend name and device id. The configuration is validated first.
    [[nodiscard]] av::core::Result<std::unique_ptr<AudioDevice>>
    open(std::string_view backend_name, std::string_view device_id, Direction direction,
         const StreamConfig& requested);

    // Opens the system default device for `direction`. It prefers devices marked is_default, and
    // falls back to the first device that supports the direction. Returns NotFound if none exists.
    [[nodiscard]] av::core::Result<std::unique_ptr<AudioDevice>>
    open_default(Direction direction, const StreamConfig& requested);

private:
    std::vector<std::unique_ptr<AudioBackend>> backends_;
};

// Creates every backend that can be used on this platform. Real hardware backends come first,
// the Null backend always comes last.
[[nodiscard]] std::vector<std::unique_ptr<AudioBackend>> create_platform_backends();

} // namespace av::audio

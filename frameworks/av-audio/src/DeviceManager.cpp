#include "av/audio/DeviceManager.hpp"

#include "av/audio/NullBackend.hpp"
#include "av/core/Log.hpp"

#include <utility>

#if defined(AV_AUDIO_HAS_ALSA)
#include "av/audio/AlsaBackend.hpp"
#endif

namespace av::audio {

using av::core::Error;
using av::core::ErrorCode;

void DeviceManager::add_backend(std::unique_ptr<AudioBackend> backend) {
    if (backend) {
        backends_.push_back(std::move(backend));
    }
}

std::vector<DeviceInfo> DeviceManager::enumerate() const {
    std::vector<DeviceInfo> all;
    for (const auto& backend : backends_) {
        auto found = backend->enumerate();
        if (!found) {
            av::core::Logger::warning(std::string("audio backend ") + std::string(backend->name()) +
                                      " failed to enumerate devices: " + found.error().message);
            continue;
        }
        for (auto& device : found.value()) {
            all.push_back(std::move(device));
        }
    }
    return all;
}

av::core::Result<std::unique_ptr<AudioDevice>> DeviceManager::open(std::string_view backend_name,
                                                                   std::string_view device_id,
                                                                   Direction direction,
                                                                   const StreamConfig& requested) {
    if (auto status = validate(requested); !status.ok()) {
        return status.error();
    }
    for (const auto& backend : backends_) {
        if (backend->name() == backend_name) {
            return backend->open(device_id, direction, requested);
        }
    }
    return Error{ErrorCode::NotFound, "no audio backend named '" + std::string(backend_name) + "'"};
}

av::core::Result<std::unique_ptr<AudioDevice>>
DeviceManager::open_default(Direction direction, const StreamConfig& requested) {
    if (auto status = validate(requested); !status.ok()) {
        return status.error();
    }

    const DeviceInfo* fallback = nullptr;
    std::vector<DeviceInfo> devices = enumerate();
    for (const DeviceInfo& device : devices) {
        if (!device.supports(direction)) {
            continue;
        }
        if (device.is_default) {
            return open(device.backend, device.id, direction, requested);
        }
        if (fallback == nullptr) {
            fallback = &device;
        }
    }
    if (fallback != nullptr) {
        return open(fallback->backend, fallback->id, direction, requested);
    }
    return Error{ErrorCode::NotFound,
                 std::string("no ") + std::string(to_string(direction)) + " device is available"};
}

std::vector<std::unique_ptr<AudioBackend>> create_platform_backends() {
    std::vector<std::unique_ptr<AudioBackend>> backends;
#if defined(AV_AUDIO_HAS_ALSA)
    backends.push_back(std::make_unique<AlsaBackend>());
#endif
    // WASAPI (Windows) is planned for M02 and needs a Windows host to implement and test.
    // See docs/reports/M02-report.md.
    backends.push_back(std::make_unique<NullBackend>());
    return backends;
}

} // namespace av::audio

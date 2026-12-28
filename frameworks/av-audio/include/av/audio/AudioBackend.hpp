#pragma once

#include "av/audio/AudioTypes.hpp"
#include "av/core/Result.hpp"

#include <memory>
#include <string_view>
#include <vector>

namespace av::audio {

// An opened device. Owned by the caller; closes itself when destroyed.
//
// Threading: control thread only. Real-time callbacks are added in M03 and use a separate
// interface. Nothing in this class may be called from an audio callback.
class AudioDevice {
public:
    AudioDevice() = default;
    AudioDevice(const AudioDevice&) = delete;
    AudioDevice& operator=(const AudioDevice&) = delete;
    virtual ~AudioDevice() = default;

    [[nodiscard]] virtual const DeviceInfo& info() const noexcept = 0;
    // The parameters the device accepted. They can differ from the request, so check them.
    [[nodiscard]] virtual const StreamConfig& config() const noexcept = 0;
    [[nodiscard]] virtual bool is_open() const noexcept = 0;
    // Idempotent. Releases the hardware or backend handle.
    virtual void close() noexcept = 0;
};

// A platform audio API implementation (ALSA, WASAPI, Null, ...).
//
// Threading: enumerate() and open() are control-thread operations and may block.
class AudioBackend {
public:
    AudioBackend() = default;
    AudioBackend(const AudioBackend&) = delete;
    AudioBackend& operator=(const AudioBackend&) = delete;
    virtual ~AudioBackend() = default;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    // Lists the devices this backend can use right now.
    [[nodiscard]] virtual av::core::Result<std::vector<DeviceInfo>> enumerate() = 0;

    // Opens `device_id` for `direction` with the requested parameters. The parameters are
    // validated by the caller (DeviceManager). Backends must still report failures as errors.
    [[nodiscard]] virtual av::core::Result<std::unique_ptr<AudioDevice>>
    open(std::string_view device_id, Direction direction, const StreamConfig& requested) = 0;
};

} // namespace av::audio

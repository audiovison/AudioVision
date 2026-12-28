#pragma once

#include "av/audio/AudioTypes.hpp"
#include "av/core/Result.hpp"

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace av::audio {

// Result of one block transfer. Plain data, safe to use on the real-time thread.
struct IoResult {
    std::size_t frames = 0; // frames transferred
    bool xrun = false;      // an underrun or overrun happened and was recovered
    bool failed = false;    // the device is unusable and the stream must stop
};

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

    // Interleaved Float32 block I/O, used by the audio engine's real-time thread.
    // Each call may transfer fewer frames than requested. The caller loops until done.
    // An xrun (underrun or overrun) is reported with `xrun`, and the device is recovered.
    [[nodiscard]] virtual IoResult write_interleaved(const float* samples,
                                                     std::size_t frames) noexcept = 0;
    [[nodiscard]] virtual IoResult read_interleaved(float* samples,
                                                    std::size_t frames) noexcept = 0;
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

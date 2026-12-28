#include "av/audio/NullBackend.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <utility>

namespace av::audio {

namespace {

DeviceInfo make_null_info() {
    DeviceInfo info;
    info.backend = "Null";
    info.id = std::string(NullBackend::kDeviceId);
    info.name = "Silent device (no hardware)";
    info.is_default = true;
    info.max_output_channels = 32;
    info.max_input_channels = 32;
    return info;
}

class NullDevice final : public AudioDevice {
public:
    NullDevice(DeviceInfo info, StreamConfig config) : info_(std::move(info)), config_(config) {}

    const DeviceInfo& info() const noexcept override { return info_; }
    const StreamConfig& config() const noexcept override { return config_; }
    bool is_open() const noexcept override { return open_; }
    void close() noexcept override { open_ = false; }

    IoResult write_interleaved(const float* /*samples*/, std::size_t frames) noexcept override {
        return IoResult{frames, false, !open_};
    }

    IoResult read_interleaved(float* samples, std::size_t frames) noexcept override {
        if (!open_) {
            return IoResult{0, false, true};
        }
        std::fill_n(samples, frames * config_.channels, 0.0f);
        return IoResult{frames, false, false};
    }

private:
    DeviceInfo info_;
    StreamConfig config_;
    bool open_ = true;
};

} // namespace

av::core::Result<std::vector<DeviceInfo>> NullBackend::enumerate() {
    return std::vector<DeviceInfo>{make_null_info()};
}

av::core::Result<std::unique_ptr<AudioDevice>> NullBackend::open(std::string_view device_id,
                                                                 Direction /*direction*/,
                                                                 const StreamConfig& requested) {
    using av::core::Error;
    using av::core::ErrorCode;

    if (device_id != kDeviceId) {
        return Error{ErrorCode::NotFound,
                     "no Null device with id '" + std::string(device_id) + "'"};
    }
    if (auto status = validate(requested); !status.ok()) {
        return status.error();
    }
    // The null device accepts every valid request exactly as asked.
    // Both directions behave the same way on the null device.
    std::unique_ptr<AudioDevice> device = std::make_unique<NullDevice>(make_null_info(), requested);
    return device;
}

} // namespace av::audio

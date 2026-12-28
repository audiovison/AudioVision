#include "av/audio/AlsaBackend.hpp"

#include "av/core/Log.hpp"

#include <alsa/asoundlib.h>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace av::audio {

namespace {

using av::core::Error;
using av::core::ErrorCode;

snd_pcm_format_t to_alsa_format(SampleFormat format) noexcept {
    switch (format) {
    case SampleFormat::Float32:
        return SND_PCM_FORMAT_FLOAT_LE;
    case SampleFormat::Int16:
        return SND_PCM_FORMAT_S16_LE;
    case SampleFormat::Int32:
        return SND_PCM_FORMAT_S32_LE;
    }
    return SND_PCM_FORMAT_UNKNOWN;
}

snd_pcm_stream_t to_alsa_stream(Direction direction) noexcept {
    return direction == Direction::Output ? SND_PCM_STREAM_PLAYBACK : SND_PCM_STREAM_CAPTURE;
}

// Hardware parameter containers are allocated on the heap (never on the stack) and freed by RAII.
using HwParamsPtr = std::unique_ptr<snd_pcm_hw_params_t, decltype(&snd_pcm_hw_params_free)>;

HwParamsPtr make_hw_params() {
    snd_pcm_hw_params_t* params = nullptr;
    if (snd_pcm_hw_params_malloc(&params) < 0) {
        return HwParamsPtr(nullptr, &snd_pcm_hw_params_free);
    }
    return HwParamsPtr(params, &snd_pcm_hw_params_free);
}

Error map_error(int alsa_error, std::string_view context) {
    ErrorCode code = ErrorCode::IoError;
    switch (alsa_error) {
    case -ENOENT:
    case -ENODEV:
        code = ErrorCode::NotFound;
        break;
    case -EBUSY:
    case -EACCES:
        code = ErrorCode::InvalidState;
        break;
    case -EINVAL:
        code = ErrorCode::Unsupported;
        break;
    default:
        break;
    }
    return Error{code, std::string(context) + ": " + snd_strerror(alsa_error)};
}

// Reads one hint field from snd_device_name_hint(). The returned string is copied and freed.
std::optional<std::string> read_hint(void* hint, const char* key) {
    char* value = snd_device_name_get_hint(hint, key);
    if (value == nullptr) {
        return std::nullopt;
    }
    std::string result(value);
    std::free(value);
    return result;
}

// Opens the device briefly to read its channel limit. Devices that are busy or unusable are
// skipped.
std::optional<std::uint16_t> probe_channels(const std::string& name, snd_pcm_stream_t stream) {
    snd_pcm_t* pcm = nullptr;
    if (snd_pcm_open(&pcm, name.c_str(), stream, SND_PCM_NONBLOCK) < 0) {
        return std::nullopt;
    }
    std::optional<std::uint16_t> channels;
    HwParamsPtr params = make_hw_params();
    if (params && snd_pcm_hw_params_any(pcm, params.get()) >= 0) {
        unsigned int max_channels = 0;
        if (snd_pcm_hw_params_get_channels_max(params.get(), &max_channels) >= 0 &&
            max_channels > 0) {
            channels = static_cast<std::uint16_t>(max_channels > 32 ? 32 : max_channels);
        }
    }
    snd_pcm_close(pcm);
    return channels;
}

class AlsaDevice final : public AudioDevice {
public:
    AlsaDevice(snd_pcm_t* pcm, DeviceInfo info, StreamConfig config)
        : pcm_(pcm), info_(std::move(info)), config_(config) {}

    ~AlsaDevice() override { close(); }

    const DeviceInfo& info() const noexcept override { return info_; }
    const StreamConfig& config() const noexcept override { return config_; }
    bool is_open() const noexcept override { return pcm_ != nullptr; }

    void close() noexcept override {
        if (pcm_ != nullptr) {
            snd_pcm_close(pcm_);
            pcm_ = nullptr;
        }
    }

    IoResult write_interleaved(const float* samples, std::size_t frames) noexcept override {
        if (pcm_ == nullptr) {
            return IoResult{0, false, true};
        }
        const snd_pcm_sframes_t written = snd_pcm_writei(pcm_, samples, frames);
        if (written >= 0) {
            return IoResult{static_cast<std::size_t>(written), false, false};
        }
        if (written == -EPIPE) {
            // Underrun: the device stopped because the buffer ran dry. Re-prepare and let the
            // caller retry.
            snd_pcm_prepare(pcm_);
            return IoResult{0, true, false};
        }
        return IoResult{0, false, true};
    }

    IoResult read_interleaved(float* samples, std::size_t frames) noexcept override {
        if (pcm_ == nullptr) {
            return IoResult{0, false, true};
        }
        const snd_pcm_sframes_t read = snd_pcm_readi(pcm_, samples, frames);
        if (read >= 0) {
            return IoResult{static_cast<std::size_t>(read), false, false};
        }
        if (read == -EPIPE) {
            // Overrun: samples were lost because nobody read them in time.
            snd_pcm_prepare(pcm_);
            return IoResult{0, true, false};
        }
        return IoResult{0, false, true};
    }

private:
    snd_pcm_t* pcm_;
    DeviceInfo info_;
    StreamConfig config_;
};

} // namespace

av::core::Result<std::vector<DeviceInfo>> AlsaBackend::enumerate() {
    void** hints = nullptr;
    if (const int err = snd_device_name_hint(-1, "pcm", &hints); err < 0) {
        return map_error(err, "snd_device_name_hint");
    }

    std::vector<DeviceInfo> devices;
    for (void** hint = hints; *hint != nullptr; ++hint) {
        const auto name = read_hint(*hint, "NAME");
        if (!name) {
            continue;
        }
        // IOID is "Output" or "Input" for directional devices and absent for devices usable both
        // ways.
        const auto ioid = read_hint(*hint, "IOID");
        const bool wants_output = !ioid || *ioid == "Output";
        const bool wants_input = !ioid || *ioid == "Input";

        DeviceInfo info;
        info.backend = "ALSA";
        info.id = *name;
        info.name = read_hint(*hint, "DESC").value_or(*name);
        for (char& c : info.name) {
            if (c == '\n') {
                c = ' ';
            }
        }
        info.is_default = (*name == "default");

        if (wants_output) {
            if (auto channels = probe_channels(*name, SND_PCM_STREAM_PLAYBACK)) {
                info.max_output_channels = *channels;
            }
        }
        if (wants_input) {
            if (auto channels = probe_channels(*name, SND_PCM_STREAM_CAPTURE)) {
                info.max_input_channels = *channels;
            }
        }
        if (info.max_output_channels > 0 || info.max_input_channels > 0) {
            devices.push_back(std::move(info));
        }
    }
    snd_device_name_free_hint(hints);
    return devices;
}

av::core::Result<std::unique_ptr<AudioDevice>>
AlsaBackend::open(std::string_view device_id, Direction direction, const StreamConfig& requested) {
    if (auto status = validate(requested); !status.ok()) {
        return status.error();
    }

    const std::string name(device_id);
    snd_pcm_t* pcm = nullptr;
    if (const int err = snd_pcm_open(&pcm, name.c_str(), to_alsa_stream(direction), 0); err < 0) {
        return map_error(err, "open '" + name + "'");
    }

    // Any failure below must release the handle. The guard does that automatically.
    struct PcmGuard {
        snd_pcm_t* pcm;
        ~PcmGuard() {
            if (pcm != nullptr) {
                snd_pcm_close(pcm);
            }
        }
    } guard{pcm};

    HwParamsPtr params = make_hw_params();
    if (!params) {
        return Error{ErrorCode::ResourceExhausted, "cannot allocate ALSA hardware parameters"};
    }
    if (int err = snd_pcm_hw_params_any(pcm, params.get()); err < 0) {
        return map_error(err, "hw_params_any");
    }
    if (int err = snd_pcm_hw_params_set_access(pcm, params.get(), SND_PCM_ACCESS_RW_INTERLEAVED);
        err < 0) {
        return map_error(err, "interleaved access not supported");
    }
    if (int err = snd_pcm_hw_params_set_format(pcm, params.get(), to_alsa_format(requested.format));
        err < 0) {
        return map_error(err, std::string("format ") + std::string(to_string(requested.format)) +
                                  " not supported");
    }
    if (int err = snd_pcm_hw_params_set_channels(pcm, params.get(), requested.channels); err < 0) {
        return map_error(err,
                         "channel count " + std::to_string(requested.channels) + " not supported");
    }

    // Rate and period sizes are negotiated: the device may choose the nearest value it supports.
    unsigned int rate = requested.sample_rate;
    if (int err = snd_pcm_hw_params_set_rate_near(pcm, params.get(), &rate, nullptr); err < 0) {
        return map_error(err, "sample rate not supported");
    }
    snd_pcm_uframes_t period = requested.buffer_frames;
    if (int err = snd_pcm_hw_params_set_period_size_near(pcm, params.get(), &period, nullptr);
        err < 0) {
        return map_error(err, "period size not supported");
    }
    snd_pcm_uframes_t buffer = period * 4;
    if (int err = snd_pcm_hw_params_set_buffer_size_near(pcm, params.get(), &buffer); err < 0) {
        return map_error(err, "buffer size not supported");
    }
    if (int err = snd_pcm_hw_params(pcm, params.get()); err < 0) {
        return map_error(err, "applying hardware parameters");
    }

    // Read back what the device actually accepted.
    unsigned int accepted_rate = 0;
    int accepted_direction = 0;
    snd_pcm_hw_params_get_rate(params.get(), &accepted_rate, &accepted_direction);
    snd_pcm_uframes_t accepted_period = 0;
    snd_pcm_hw_params_get_period_size(params.get(), &accepted_period, nullptr);
    unsigned int accepted_channels = 0;
    snd_pcm_hw_params_get_channels(params.get(), &accepted_channels);

    StreamConfig negotiated;
    negotiated.sample_rate = static_cast<std::uint32_t>(accepted_rate);
    negotiated.channels = static_cast<std::uint16_t>(accepted_channels);
    negotiated.buffer_frames = static_cast<std::uint32_t>(accepted_period);
    negotiated.format = requested.format;

    DeviceInfo info;
    info.backend = "ALSA";
    info.id = name;
    info.name = name;
    info.is_default = (name == "default");
    if (direction == Direction::Output) {
        info.max_output_channels = static_cast<std::uint16_t>(accepted_channels);
    } else {
        info.max_input_channels = static_cast<std::uint16_t>(accepted_channels);
    }

    // Ownership of the handle moves to the device.
    guard.pcm = nullptr;
    std::unique_ptr<AudioDevice> device =
        std::make_unique<AlsaDevice>(pcm, std::move(info), negotiated);
    return device;
}

} // namespace av::audio

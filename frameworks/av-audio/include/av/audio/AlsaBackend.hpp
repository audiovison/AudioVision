#pragma once

#include "av/audio/AudioBackend.hpp"

namespace av::audio {

// Linux backend based on ALSA (alsa-lib). PipeWire and JACK are reached through their ALSA
// compatibility devices until dedicated backends are added (planned, see the M02 report).
//
// Available only when AV_AUDIO_HAS_ALSA is defined (alsa-lib headers were found at configure time).
class AlsaBackend final : public AudioBackend {
public:
    [[nodiscard]] std::string_view name() const noexcept override { return "ALSA"; }
    [[nodiscard]] av::core::Result<std::vector<DeviceInfo>> enumerate() override;
    [[nodiscard]] av::core::Result<std::unique_ptr<AudioDevice>>
    open(std::string_view device_id, Direction direction, const StreamConfig& requested) override;
};

} // namespace av::audio

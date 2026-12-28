#pragma once

#include "av/arrange/Arrangement.hpp"
#include "av/audio/AudioProcessor.hpp"
#include "av/core/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace av::arrange {

// Plays an arrangement through the M03 engine. It is an AudioProcessor, so it runs on the
// real-time thread.
//
// Usage: call load() on the control thread while the engine is not processing this player.
// Then start the engine. load() copies the audible clips into a preallocated list. process()
// reads only that list and never allocates.
//
// Mixing rules:
//  - Clips sum. Overlapping clips add.
//  - Effective gain = track gain * clip gain. Muted tracks are silent. If any track is soloed,
//    only soloed tracks are audible (a muted soloed track is silent).
//  - Channels: a mono asset is copied to every output channel. Otherwise output channel c
//    reads asset channel min(c, asset channels - 1).
//  - Transport stopped: output is silence.
//  - Sample rate is not converted. The engine must run at the arrangement sample rate.
class ArrangementPlayer final : public av::audio::AudioProcessor {
public:
    static constexpr std::size_t kDefaultMaxVoices = 4096;

    [[nodiscard]] av::core::Status load(const Arrangement& arrangement,
                                        std::size_t max_voices = kDefaultMaxVoices);

    [[nodiscard]] std::size_t voice_count() const noexcept { return voices_.size(); }
    [[nodiscard]] std::uint32_t sample_rate() const noexcept { return sample_rate_; }

    void process(av::audio::AudioBufferView output, av::audio::ConstAudioBufferView input,
                 const av::audio::TransportInfo& transport) noexcept override;

private:
    struct Voice {
        const float* data = nullptr;
        std::uint16_t channels = 0;
        std::uint64_t start_frame = 0;
        std::uint64_t source_offset = 0;
        std::uint64_t length_frames = 0;
        float gain = 1.0f;
    };

    std::vector<Voice> voices_;
    // Keeps the sample buffers alive while voices point into them.
    std::vector<std::shared_ptr<const AudioAsset>> assets_;
    std::uint32_t sample_rate_ = 0;
};

} // namespace av::arrange

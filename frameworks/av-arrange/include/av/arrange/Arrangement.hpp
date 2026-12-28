#pragma once

#include "av/arrange/Timeline.hpp"
#include "av/core/Result.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Arrangement model: tracks, clips and audio assets on a timeline.
//
// Threading: the Arrangement is a control-thread object. It is not safe to edit it while an
// ArrangementPlayer is processing audio from a copy of it. The player copies what it needs in
// ArrangementPlayer::load(), so edits take effect at the next load.
//
// Ids are 1-based and never reused. 0 is never a valid id.

namespace av::arrange {

using TrackId = std::uint32_t;
using ClipId = std::uint32_t;
using AssetId = std::uint32_t;

inline constexpr std::uint32_t kMinSampleRate = 8000;
inline constexpr std::uint32_t kMaxSampleRate = 768000;
inline constexpr std::uint16_t kMaxChannels = 8;
inline constexpr std::size_t kMaxTrackNameLength = 64;
inline constexpr float kMaxGain = 16.0f;

// Decoded audio held in memory. Interleaved Float32 samples, frame f channel c at samples[f *
// channels + c].
struct AudioAsset {
    std::uint32_t sample_rate = 0;
    std::uint16_t channels = 0;
    std::vector<float> samples;

    [[nodiscard]] std::uint64_t frames() const noexcept {
        return channels == 0 ? 0 : static_cast<std::uint64_t>(samples.size() / channels);
    }
};

// A piece of an asset placed on a track. The clip plays asset frames
// [source_offset, source_offset + length_frames) starting at timeline frame start_frame.
struct Clip {
    ClipId id = 0;
    AssetId asset = 0;
    std::uint64_t start_frame = 0;
    std::uint64_t source_offset = 0;
    std::uint64_t length_frames = 0;
    float gain = 1.0f;
};

struct Track {
    TrackId id = 0;
    std::string name;
    float gain = 1.0f;
    bool muted = false;
    bool soloed = false;
    std::vector<Clip> clips;
};

class Arrangement {
public:
    [[nodiscard]] static av::core::Result<Arrangement> create(std::uint32_t sample_rate, double bpm,
                                                              TimeSignature signature = {});

    [[nodiscard]] std::uint32_t sample_rate() const noexcept { return sample_rate_; }
    [[nodiscard]] double bpm() const noexcept { return bpm_; }
    [[nodiscard]] TimeSignature time_signature() const noexcept { return signature_; }

    av::core::Status set_bpm(double bpm);
    av::core::Status set_time_signature(TimeSignature signature);

    // The asset must match the arrangement sample rate. There is no resampling.
    av::core::Result<AssetId> add_asset(AudioAsset asset);
    [[nodiscard]] std::shared_ptr<const AudioAsset> asset(AssetId id) const noexcept;

    av::core::Result<TrackId> add_track(std::string name);
    av::core::Status set_track_gain(TrackId id, float gain);
    av::core::Status set_track_muted(TrackId id, bool muted);
    av::core::Status set_track_soloed(TrackId id, bool soloed);

    av::core::Result<ClipId> add_clip(TrackId track, AssetId asset, std::uint64_t start_frame,
                                      std::uint64_t source_offset, std::uint64_t length_frames,
                                      float gain = 1.0f);
    av::core::Status set_clip_gain(ClipId id, float gain);

    [[nodiscard]] const std::vector<Track>& tracks() const noexcept { return tracks_; }
    [[nodiscard]] const Track* find_track(TrackId id) const noexcept;
    [[nodiscard]] bool any_soloed() const noexcept;
    // First frame after the last clip. 0 when there are no clips.
    [[nodiscard]] std::uint64_t end_frame() const noexcept;

private:
    Arrangement(std::uint32_t sample_rate, double bpm, TimeSignature signature);
    Track* find_track_mut(TrackId id) noexcept;

    std::uint32_t sample_rate_ = 0;
    double bpm_ = 120.0;
    TimeSignature signature_{};
    std::vector<std::shared_ptr<const AudioAsset>> assets_; // AssetId = index + 1
    std::vector<Track> tracks_;                             // TrackId = index + 1
    ClipId next_clip_id_ = 1;
};

} // namespace av::arrange

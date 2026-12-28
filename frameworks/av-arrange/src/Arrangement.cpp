#include "av/arrange/Arrangement.hpp"

#include <cmath>
#include <limits>
#include <utility>

namespace av::arrange {

using av::core::Error;
using av::core::ErrorCode;
using av::core::Result;
using av::core::Status;

namespace {

Error make_error(ErrorCode code, const char* message) {
    return Error{code, message};
}

bool valid_gain(float gain) noexcept {
    return std::isfinite(gain) && gain >= 0.0f && gain <= kMaxGain;
}

} // namespace

Arrangement::Arrangement(std::uint32_t sample_rate, double bpm, TimeSignature signature)
    : sample_rate_(sample_rate), bpm_(bpm), signature_(signature) {}

Result<Arrangement> Arrangement::create(std::uint32_t sample_rate, double bpm,
                                        TimeSignature signature) {
    if (sample_rate < kMinSampleRate || sample_rate > kMaxSampleRate) {
        return make_error(ErrorCode::OutOfRange, "sample rate must be 8000..768000 Hz");
    }
    if (!is_valid_tempo(bpm)) {
        return make_error(ErrorCode::OutOfRange, "tempo must be 20..400 BPM");
    }
    if (!is_valid_time_signature(signature)) {
        return make_error(ErrorCode::InvalidArgument, "unsupported time signature");
    }
    return Arrangement(sample_rate, bpm, signature);
}

Status Arrangement::set_bpm(double bpm) {
    if (!is_valid_tempo(bpm)) {
        return make_error(ErrorCode::OutOfRange, "tempo must be 20..400 BPM");
    }
    bpm_ = bpm;
    return std::monostate{};
}

Status Arrangement::set_time_signature(TimeSignature signature) {
    if (!is_valid_time_signature(signature)) {
        return make_error(ErrorCode::InvalidArgument, "unsupported time signature");
    }
    signature_ = signature;
    return std::monostate{};
}

Result<AssetId> Arrangement::add_asset(AudioAsset asset) {
    if (asset.sample_rate != sample_rate_) {
        return make_error(ErrorCode::InvalidArgument,
                          "asset sample rate differs from the arrangement (no resampling)");
    }
    if (asset.channels == 0 || asset.channels > kMaxChannels) {
        return make_error(ErrorCode::InvalidArgument, "asset must have 1..8 channels");
    }
    if (asset.samples.empty() || asset.samples.size() % asset.channels != 0) {
        return make_error(ErrorCode::InvalidArgument,
                          "asset samples must be non-empty and a whole number of frames");
    }
    for (const float sample : asset.samples) {
        if (!std::isfinite(sample)) {
            return make_error(ErrorCode::InvalidArgument, "asset contains non-finite samples");
        }
    }
    assets_.push_back(std::make_shared<const AudioAsset>(std::move(asset)));
    return static_cast<AssetId>(assets_.size());
}

std::shared_ptr<const AudioAsset> Arrangement::asset(AssetId id) const noexcept {
    if (id == 0 || id > assets_.size()) {
        return nullptr;
    }
    return assets_[id - 1];
}

Result<TrackId> Arrangement::add_track(std::string name) {
    if (name.size() > kMaxTrackNameLength) {
        return make_error(ErrorCode::InvalidArgument, "track name is longer than 64 bytes");
    }
    Track track;
    track.id = static_cast<TrackId>(tracks_.size() + 1);
    track.name = std::move(name);
    tracks_.push_back(std::move(track));
    return tracks_.back().id;
}

Track* Arrangement::find_track_mut(TrackId id) noexcept {
    if (id == 0 || id > tracks_.size()) {
        return nullptr;
    }
    return &tracks_[id - 1];
}

const Track* Arrangement::find_track(TrackId id) const noexcept {
    if (id == 0 || id > tracks_.size()) {
        return nullptr;
    }
    return &tracks_[id - 1];
}

Status Arrangement::set_track_gain(TrackId id, float gain) {
    Track* track = find_track_mut(id);
    if (track == nullptr) {
        return make_error(ErrorCode::NotFound, "no such track");
    }
    if (!valid_gain(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be finite and 0..16");
    }
    track->gain = gain;
    return std::monostate{};
}

Status Arrangement::set_track_muted(TrackId id, bool muted) {
    Track* track = find_track_mut(id);
    if (track == nullptr) {
        return make_error(ErrorCode::NotFound, "no such track");
    }
    track->muted = muted;
    return std::monostate{};
}

Status Arrangement::set_track_soloed(TrackId id, bool soloed) {
    Track* track = find_track_mut(id);
    if (track == nullptr) {
        return make_error(ErrorCode::NotFound, "no such track");
    }
    track->soloed = soloed;
    return std::monostate{};
}

Result<ClipId> Arrangement::add_clip(TrackId track_id, AssetId asset_id, std::uint64_t start_frame,
                                     std::uint64_t source_offset, std::uint64_t length_frames,
                                     float gain) {
    Track* track = find_track_mut(track_id);
    if (track == nullptr) {
        return make_error(ErrorCode::NotFound, "no such track");
    }
    if (asset_id == 0 || asset_id > assets_.size()) {
        return make_error(ErrorCode::NotFound, "no such asset");
    }
    if (length_frames == 0) {
        return make_error(ErrorCode::InvalidArgument, "clip length must be at least one frame");
    }
    if (!valid_gain(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be finite and 0..16");
    }
    const std::uint64_t asset_frames = assets_[asset_id - 1]->frames();
    if (source_offset > asset_frames || length_frames > asset_frames - source_offset) {
        return make_error(ErrorCode::OutOfRange, "clip source range is outside the asset");
    }
    if (start_frame > std::numeric_limits<std::uint64_t>::max() - length_frames) {
        return make_error(ErrorCode::OutOfRange, "clip end overflows the timeline");
    }
    Clip clip;
    clip.id = next_clip_id_;
    clip.asset = asset_id;
    clip.start_frame = start_frame;
    clip.source_offset = source_offset;
    clip.length_frames = length_frames;
    clip.gain = gain;
    track->clips.push_back(clip);
    ++next_clip_id_;
    return clip.id;
}

Status Arrangement::set_clip_gain(ClipId id, float gain) {
    if (!valid_gain(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be finite and 0..16");
    }
    for (Track& track : tracks_) {
        for (Clip& clip : track.clips) {
            if (clip.id == id) {
                clip.gain = gain;
                return std::monostate{};
            }
        }
    }
    return make_error(ErrorCode::NotFound, "no such clip");
}

bool Arrangement::any_soloed() const noexcept {
    for (const Track& track : tracks_) {
        if (track.soloed) {
            return true;
        }
    }
    return false;
}

std::uint64_t Arrangement::end_frame() const noexcept {
    std::uint64_t end = 0;
    for (const Track& track : tracks_) {
        for (const Clip& clip : track.clips) {
            const std::uint64_t clip_end = clip.start_frame + clip.length_frames;
            if (clip_end > end) {
                end = clip_end;
            }
        }
    }
    return end;
}

} // namespace av::arrange

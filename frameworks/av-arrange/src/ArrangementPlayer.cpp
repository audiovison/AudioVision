#include "av/arrange/ArrangementPlayer.hpp"

#include <algorithm>

namespace av::arrange {

using av::audio::AudioBufferView;
using av::audio::ConstAudioBufferView;
using av::audio::TransportInfo;
using av::core::ErrorCode;
using av::core::Status;

Status ArrangementPlayer::load(const Arrangement& arrangement, std::size_t max_voices) {
    // Control thread only: allocates here so process() does not have to.
    if (max_voices == 0) {
        return av::core::Error{ErrorCode::InvalidArgument, "max_voices must be at least 1"};
    }
    voices_.clear();
    assets_.clear();
    sample_rate_ = arrangement.sample_rate();
    voices_.reserve(max_voices);

    const bool solo_active = arrangement.any_soloed();
    for (const Track& track : arrangement.tracks()) {
        if (track.muted || (solo_active && !track.soloed)) {
            continue;
        }
        for (const Clip& clip : track.clips) {
            if (voices_.size() >= max_voices) {
                return av::core::Error{ErrorCode::ResourceExhausted,
                                       "too many audible clips for max_voices"};
            }
            std::shared_ptr<const AudioAsset> asset = arrangement.asset(clip.asset);
            if (!asset) {
                return av::core::Error{ErrorCode::NotFound, "clip refers to a missing asset"};
            }
            if (std::find(assets_.begin(), assets_.end(), asset) == assets_.end()) {
                assets_.push_back(asset);
            }
            Voice voice;
            voice.data = asset->samples.data();
            voice.channels = asset->channels;
            voice.start_frame = clip.start_frame;
            voice.source_offset = clip.source_offset;
            voice.length_frames = clip.length_frames;
            voice.gain = track.gain * clip.gain;
            voices_.push_back(voice);
        }
    }
    return std::monostate{};
}

void ArrangementPlayer::process(AudioBufferView output, ConstAudioBufferView /*input*/,
                                const TransportInfo& transport) noexcept {
    if (output.empty()) {
        return;
    }
    std::fill_n(output.data, output.frames * output.channels, 0.0f);
    if (!transport.playing) {
        return;
    }

    const std::uint64_t block_start = transport.position_frames;
    const std::uint64_t block_end = block_start + static_cast<std::uint64_t>(output.frames);

    for (const Voice& voice : voices_) {
        const std::uint64_t voice_end = voice.start_frame + voice.length_frames;
        if (voice_end <= block_start || voice.start_frame >= block_end) {
            continue;
        }
        const std::uint64_t from = std::max(block_start, voice.start_frame);
        const std::uint64_t to = std::min(block_end, voice_end);
        const std::size_t src_channels = voice.channels;
        const std::size_t dst_channels = output.channels;

        for (std::uint64_t frame = from; frame < to; ++frame) {
            const auto out_frame = static_cast<std::size_t>(frame - block_start);
            const auto src_frame =
                static_cast<std::size_t>(voice.source_offset + (frame - voice.start_frame));
            const float* src = voice.data + src_frame * src_channels;
            float* dst = output.data + out_frame * dst_channels;
            for (std::size_t c = 0; c < dst_channels; ++c) {
                const std::size_t src_channel =
                    src_channels == 1 ? 0 : std::min(c, src_channels - 1);
                dst[c] += src[src_channel] * voice.gain;
            }
        }
    }
}

} // namespace av::arrange

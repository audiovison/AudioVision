#include "MiniTest.hpp"
#include "av/arrange/ArrangementPlayer.hpp"

#include <cmath>
#include <vector>

using namespace av::arrange;
using av::audio::AudioBufferView;
using av::audio::ConstAudioBufferView;
using av::audio::TransportInfo;
using av::core::ErrorCode;

namespace {

constexpr std::uint32_t kRate = 48000;

// Mono asset whose sample i is (i + 1) / 100, so every frame is identifiable.
AudioAsset ramp_asset(std::size_t frames) {
    AudioAsset asset;
    asset.sample_rate = kRate;
    asset.channels = 1;
    asset.samples.resize(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        asset.samples[i] = static_cast<float>(i + 1) / 100.0f;
    }
    return asset;
}

// Renders one block of `frames` frames starting at `position` into `out` (interleaved).
void render(ArrangementPlayer& player, std::vector<float>& out, std::size_t channels,
            std::size_t frames, std::uint64_t position, bool playing = true) {
    out.assign(frames * channels, 9.0f); // garbage on purpose: the player must overwrite it
    AudioBufferView view{out.data(), channels, frames};
    ConstAudioBufferView none{};
    TransportInfo transport;
    transport.position_frames = position;
    transport.playing = playing;
    player.process(view, none, transport);
}

} // namespace

AV_TEST("Stopped transport renders silence") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(ramp_asset(64)).value();
    AV_CHECK(arr.add_clip(track, asset, 0, 0, 64).ok());
    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());
    std::vector<float> out;
    render(player, out, 1, 32, 0, false);
    for (const float s : out) {
        AV_CHECK(s == 0.0f);
    }
}

AV_TEST("A clip starts at its exact timeline frame and reads from its source offset") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(ramp_asset(100)).value();
    AV_CHECK(arr.add_clip(track, asset, 10, 40, 5).ok()); // timeline 10..14 plays source 40..44
    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());
    AV_CHECK_EQ(player.voice_count(), std::size_t{1});

    std::vector<float> out;
    render(player, out, 1, 16, 0);
    for (std::size_t f = 0; f < 16; ++f) {
        if (f >= 10 && f < 15) {
            const float expected = static_cast<float>(40 + (f - 10) + 1) / 100.0f;
            AV_CHECK(out[f] == expected);
        } else {
            AV_CHECK(out[f] == 0.0f);
        }
    }
}

AV_TEST("A clip that crosses a block boundary is continuous") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(ramp_asset(50)).value();
    AV_CHECK(arr.add_clip(track, asset, 6, 0, 10).ok()); // timeline 6..15
    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());

    std::vector<float> first;
    std::vector<float> second;
    render(player, first, 1, 8, 0);  // frames 0..7
    render(player, second, 1, 8, 8); // frames 8..15
    // Frames 6..7 come from the first block, frames 8..13 from the second.
    AV_CHECK(first[6] == 1.0f / 100.0f);
    AV_CHECK(first[7] == 2.0f / 100.0f);
    AV_CHECK(second[0] == 3.0f / 100.0f);
    AV_CHECK(second[5] == 8.0f / 100.0f);
    AV_CHECK(second[6] == 9.0f / 100.0f);
    AV_CHECK(second[7] == 10.0f / 100.0f); // frame 15 is the last clip frame (6 + 10 - 1)
}

AV_TEST("Overlapping clips sum") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(ramp_asset(10)).value();
    AV_CHECK(arr.add_clip(track, asset, 0, 0, 4).ok());
    AV_CHECK(arr.add_clip(track, asset, 2, 0, 4).ok());
    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());
    std::vector<float> out;
    render(player, out, 1, 8, 0);
    AV_CHECK(std::fabs(out[0] - 0.01f) < 1e-6f);
    AV_CHECK(std::fabs(out[2] - (0.03f + 0.01f)) < 1e-6f); // both clips at frame 2
    AV_CHECK(std::fabs(out[5] - 0.04f) < 1e-6f);
}

AV_TEST("Track gain and clip gain multiply") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    AV_CHECK(arr.set_track_gain(track, 0.5f).ok());
    const AssetId asset = arr.add_asset(ramp_asset(4)).value();
    AV_CHECK(arr.add_clip(track, asset, 0, 0, 4, 0.5f).ok());
    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());
    std::vector<float> out;
    render(player, out, 1, 4, 0);
    AV_CHECK(std::fabs(out[1] - 0.02f * 0.25f) < 1e-7f);
}

AV_TEST("Mute silences a track and solo keeps only soloed tracks") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId a = arr.add_track("A").value();
    const TrackId b = arr.add_track("B").value();
    const AssetId asset = arr.add_asset(ramp_asset(4)).value();
    AV_CHECK(arr.add_clip(a, asset, 0, 0, 4).ok());
    AV_CHECK(arr.add_clip(b, asset, 0, 0, 4).ok());

    AV_CHECK(arr.set_track_muted(a, true).ok());
    ArrangementPlayer muted;
    AV_CHECK(muted.load(arr).ok());
    AV_CHECK_EQ(muted.voice_count(), std::size_t{1});
    std::vector<float> out;
    render(muted, out, 1, 4, 0);
    AV_CHECK(std::fabs(out[0] - 0.01f) < 1e-6f); // only B is audible

    AV_CHECK(arr.set_track_muted(a, false).ok());
    AV_CHECK(arr.set_track_soloed(b, true).ok());
    ArrangementPlayer solo;
    AV_CHECK(solo.load(arr).ok());
    AV_CHECK_EQ(solo.voice_count(), std::size_t{1});
    render(solo, out, 1, 4, 0);
    AV_CHECK(std::fabs(out[0] - 0.01f) < 1e-6f);

    // A muted track that is also soloed is silent.
    AV_CHECK(arr.set_track_muted(b, true).ok());
    ArrangementPlayer none;
    AV_CHECK(none.load(arr).ok());
    AV_CHECK_EQ(none.voice_count(), std::size_t{0});
}

AV_TEST("Mono asset is copied to stereo output; stereo asset maps channel by channel") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    const AssetId mono = arr.add_asset(ramp_asset(4)).value();
    AV_CHECK(arr.add_clip(track, mono, 0, 0, 4).ok());

    AudioAsset stereo;
    stereo.sample_rate = kRate;
    stereo.channels = 2;
    stereo.samples = {0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f, 0.7f, 0.8f};
    const AssetId st = arr.add_asset(stereo).value();
    const TrackId track2 = arr.add_track("S").value();
    AV_CHECK(arr.add_clip(track2, st, 0, 0, 4).ok());

    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());
    std::vector<float> out;
    render(player, out, 2, 4, 0);
    // Frame 0: mono 0.01 on both channels, plus stereo (0.1, 0.2).
    AV_CHECK(std::fabs(out[0] - 0.11f) < 1e-6f);
    AV_CHECK(std::fabs(out[1] - 0.21f) < 1e-6f);
    // Frame 3: mono 0.04 on both channels, plus stereo (0.7, 0.8).
    AV_CHECK(std::fabs(out[6] - 0.74f) < 1e-6f);
    AV_CHECK(std::fabs(out[7] - 0.84f) < 1e-6f);
}

AV_TEST("load() enforces max_voices and rejects zero") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(ramp_asset(4)).value();
    AV_CHECK(arr.add_clip(track, asset, 0, 0, 1).ok());
    AV_CHECK(arr.add_clip(track, asset, 1, 0, 1).ok());
    ArrangementPlayer player;
    AV_CHECK(player.load(arr, 1).error().code == ErrorCode::ResourceExhausted);
    AV_CHECK(!player.load(arr, 0).ok());
    AV_CHECK(player.load(arr, 2).ok());
    AV_CHECK_EQ(player.voice_count(), std::size_t{2});
}

AV_TEST("Empty arrangement and blocks outside all clips render silence") {
    auto arr = Arrangement::create(kRate, 120.0).value();
    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok());
    std::vector<float> out;
    render(player, out, 2, 8, 0);
    for (const float s : out) {
        AV_CHECK(s == 0.0f);
    }
}

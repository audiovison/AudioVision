#include "MiniTest.hpp"
#include "av/arrange/Arrangement.hpp"

#include <cmath>
#include <limits>
#include <string>

using namespace av::arrange;
using av::core::ErrorCode;

namespace {

AudioAsset mono_asset(std::size_t frames, std::uint32_t rate = 48000) {
    AudioAsset asset;
    asset.sample_rate = rate;
    asset.channels = 1;
    asset.samples.resize(frames);
    for (std::size_t i = 0; i < frames; ++i) {
        asset.samples[i] = static_cast<float>(i + 1) * 0.001f;
    }
    return asset;
}

Arrangement make_arrangement() {
    auto created = Arrangement::create(48000, 120.0);
    AV_CHECK(created.ok());
    return std::move(created).value();
}

} // namespace

AV_TEST("Arrangement.create validates sample rate, tempo and time signature") {
    AV_CHECK(Arrangement::create(48000, 120.0).ok());
    AV_CHECK(!Arrangement::create(7999, 120.0).ok());
    AV_CHECK(!Arrangement::create(768001, 120.0).ok());
    AV_CHECK(!Arrangement::create(48000, 500.0).ok());
    AV_CHECK(!Arrangement::create(48000, 120.0, {4, 3}).ok());
    AV_CHECK(Arrangement::create(48000, 500.0).error().code == ErrorCode::OutOfRange);
}

AV_TEST("set_bpm and set_time_signature validate their input") {
    Arrangement arr = make_arrangement();
    AV_CHECK(arr.set_bpm(90.0).ok());
    AV_CHECK(arr.bpm() == 90.0);
    AV_CHECK(!arr.set_bpm(0.0).ok());
    AV_CHECK(arr.bpm() == 90.0);
    AV_CHECK(arr.set_time_signature({3, 4}).ok());
    AV_CHECK(arr.time_signature().numerator == 3);
    AV_CHECK(!arr.set_time_signature({3, 5}).ok());
}

AV_TEST("add_asset rejects mismatched rate, bad channels, empty and non-finite data") {
    Arrangement arr = make_arrangement();
    AV_CHECK(!arr.add_asset(mono_asset(100, 44100)).ok());

    AudioAsset zero_channels = mono_asset(10);
    zero_channels.channels = 0;
    AV_CHECK(!arr.add_asset(zero_channels).ok());

    AudioAsset too_many = mono_asset(10);
    too_many.channels = 9;
    AV_CHECK(!arr.add_asset(too_many).ok());

    AudioAsset empty = mono_asset(10);
    empty.samples.clear();
    AV_CHECK(!arr.add_asset(empty).ok());

    AudioAsset ragged = mono_asset(9);
    ragged.channels = 2; // 9 samples is not a whole number of stereo frames
    AV_CHECK(!arr.add_asset(ragged).ok());

    AudioAsset nan = mono_asset(10);
    nan.samples[3] = std::nanf("");
    AV_CHECK(!arr.add_asset(nan).ok());

    auto good = arr.add_asset(mono_asset(10));
    AV_CHECK(good.ok());
    AV_CHECK(good.value() == 1);
    AV_CHECK(arr.asset(1) != nullptr);
    AV_CHECK(arr.asset(2) == nullptr);
    AV_CHECK(arr.asset(0) == nullptr);
}

AV_TEST("Track ids are 1-based, names are limited, and track setters validate ids") {
    Arrangement arr = make_arrangement();
    auto first = arr.add_track("Drums");
    AV_CHECK(first.ok());
    AV_CHECK(first.value() == 1);
    auto second = arr.add_track("Bass");
    AV_CHECK(second.value() == 2);
    AV_CHECK(arr.find_track(2) != nullptr);
    AV_CHECK(arr.find_track(2)->name == "Bass");
    AV_CHECK(arr.find_track(0) == nullptr);
    AV_CHECK(arr.find_track(3) == nullptr);

    AV_CHECK(!arr.add_track(std::string(kMaxTrackNameLength + 1, 'x')).ok());
    AV_CHECK(arr.add_track(std::string(kMaxTrackNameLength, 'x')).ok());

    AV_CHECK(arr.set_track_gain(1, 0.5f).ok());
    AV_CHECK(!arr.set_track_gain(1, -1.0f).ok());
    AV_CHECK(!arr.set_track_gain(1, std::nanf("")).ok());
    AV_CHECK(!arr.set_track_gain(99, 0.5f).ok());
    AV_CHECK(arr.set_track_muted(2, true).ok());
    AV_CHECK(arr.find_track(2)->muted);
    AV_CHECK(!arr.set_track_soloed(42, true).ok());
    AV_CHECK(!arr.any_soloed());
    AV_CHECK(arr.set_track_soloed(1, true).ok());
    AV_CHECK(arr.any_soloed());
}

AV_TEST("add_clip validates track, asset, length, source range and gain") {
    Arrangement arr = make_arrangement();
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(mono_asset(100)).value();

    AV_CHECK(!arr.add_clip(99, asset, 0, 0, 10).ok());
    AV_CHECK(!arr.add_clip(track, 99, 0, 0, 10).ok());
    AV_CHECK(!arr.add_clip(track, asset, 0, 0, 0).ok());
    AV_CHECK(!arr.add_clip(track, asset, 0, 95, 10).ok()); // runs past the end
    AV_CHECK(!arr.add_clip(track, asset, 0, 101, 0).ok()); // offset past the end
    AV_CHECK(!arr.add_clip(track, asset, 0, 0, 10, -0.5f).ok());
    AV_CHECK(!arr.add_clip(track, asset, 0, 0, 10, 17.0f).ok());
    AV_CHECK(
        !arr.add_clip(track, asset, std::numeric_limits<std::uint64_t>::max() - 2, 0, 10).ok());

    auto clip = arr.add_clip(track, asset, 1000, 10, 90, 0.5f);
    AV_CHECK(clip.ok());
    AV_CHECK(clip.value() == 1);
    AV_CHECK(arr.set_clip_gain(clip.value(), 0.25f).ok());
    AV_CHECK(!arr.set_clip_gain(999, 0.25f).ok());
    AV_CHECK(arr.tracks()[0].clips[0].gain == 0.25f);
}

AV_TEST("end_frame is the end of the last clip") {
    Arrangement arr = make_arrangement();
    AV_CHECK_EQ(arr.end_frame(), std::uint64_t{0});
    const TrackId track = arr.add_track("T").value();
    const AssetId asset = arr.add_asset(mono_asset(500)).value();
    AV_CHECK(arr.add_clip(track, asset, 100, 0, 200).ok());
    AV_CHECK(arr.add_clip(track, asset, 50, 0, 10).ok());
    AV_CHECK_EQ(arr.end_frame(), std::uint64_t{300});
}

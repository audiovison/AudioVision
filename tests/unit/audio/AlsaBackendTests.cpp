#include "MiniTest.hpp"
#include "av/audio/AlsaBackend.hpp"

#if defined(AV_AUDIO_HAS_ALSA)

// These tests use ALSA's built-in "null" PCM device. It needs no sound hardware, but it goes
// through the real alsa-lib code path (open, hw_params negotiation, close).

using av::audio::AlsaBackend;
using av::audio::Direction;
using av::audio::StreamConfig;
using av::core::ErrorCode;

AV_TEST("ALSA enumeration completes without crashing") {
    AlsaBackend backend;
    auto devices = backend.enumerate();
    AV_CHECK(devices.ok());
}

AV_TEST("ALSA opens the null playback device and negotiates the requested format") {
    AlsaBackend backend;
    StreamConfig requested{48000, 2, 256, av::audio::SampleFormat::Float32};
    auto device = backend.open("null", Direction::Output, requested);
    AV_CHECK(device.ok());
    if (device.ok()) {
        AV_CHECK(device.value()->is_open());
        AV_CHECK_EQ(device.value()->config().sample_rate, std::uint32_t{48000});
        AV_CHECK_EQ(device.value()->config().channels, std::uint16_t{2});
        AV_CHECK(device.value()->config().buffer_frames > 0);
        AV_CHECK(device.value()->config().format == av::audio::SampleFormat::Float32);
        device.value()->close();
        AV_CHECK(!device.value()->is_open());
    }
}

AV_TEST("ALSA opens the null capture device") {
    AlsaBackend backend;
    auto device = backend.open("null", Direction::Input, StreamConfig{});
    AV_CHECK(device.ok());
}

AV_TEST("ALSA reports NotFound for a device that does not exist") {
    AlsaBackend backend;
    auto device = backend.open("av-no-such-device", Direction::Output, StreamConfig{});
    AV_CHECK(!device.ok());
    AV_CHECK(device.error().code == ErrorCode::NotFound);
}

#endif

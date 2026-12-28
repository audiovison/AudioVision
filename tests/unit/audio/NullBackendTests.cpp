#include "MiniTest.hpp"
#include "av/audio/NullBackend.hpp"

using av::audio::AudioDevice;
using av::audio::Direction;
using av::audio::NullBackend;
using av::audio::StreamConfig;
using av::core::ErrorCode;

AV_TEST("NullBackend enumerates exactly one default device with both directions") {
    NullBackend backend;
    auto devices = backend.enumerate();
    AV_CHECK(devices.ok());
    if (devices.ok()) {
        AV_CHECK_EQ(devices.value().size(), std::size_t{1});
        AV_CHECK(devices.value()[0].is_default);
        AV_CHECK(devices.value()[0].supports(Direction::Output));
        AV_CHECK(devices.value()[0].supports(Direction::Input));
    }
}

AV_TEST("NullBackend accepts the requested configuration exactly") {
    NullBackend backend;
    StreamConfig requested{96000, 8, 512, av::audio::SampleFormat::Int32};
    auto device = backend.open(NullBackend::kDeviceId, Direction::Input, requested);
    AV_CHECK(device.ok());
    if (device.ok()) {
        const StreamConfig& negotiated = device.value()->config();
        AV_CHECK_EQ(negotiated.sample_rate, std::uint32_t{96000});
        AV_CHECK_EQ(negotiated.channels, std::uint16_t{8});
        AV_CHECK_EQ(negotiated.buffer_frames, std::uint32_t{512});
        AV_CHECK(negotiated.format == av::audio::SampleFormat::Int32);
    }
}

AV_TEST("NullBackend close is idempotent") {
    NullBackend backend;
    auto device = backend.open(NullBackend::kDeviceId, Direction::Output, StreamConfig{});
    AV_CHECK(device.ok());
    if (device.ok()) {
        AV_CHECK(device.value()->is_open());
        device.value()->close();
        device.value()->close();
        AV_CHECK(!device.value()->is_open());
    }
}

AV_TEST("NullBackend rejects an unknown device id") {
    NullBackend backend;
    auto device = backend.open("hw:9,9", Direction::Output, StreamConfig{});
    AV_CHECK(!device.ok());
    AV_CHECK(device.error().code == ErrorCode::NotFound);
}

AV_TEST("NullBackend rejects an invalid configuration") {
    NullBackend backend;
    StreamConfig bad;
    bad.buffer_frames = 1;
    auto device = backend.open(NullBackend::kDeviceId, Direction::Output, bad);
    AV_CHECK(!device.ok());
    AV_CHECK(device.error().code == ErrorCode::OutOfRange);
}

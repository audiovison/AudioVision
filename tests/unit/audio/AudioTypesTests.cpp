#include "MiniTest.hpp"
#include "av/audio/AudioTypes.hpp"

#include <string>

using av::audio::DeviceInfo;
using av::audio::Direction;
using av::audio::SampleFormat;
using av::audio::StreamConfig;
using av::core::ErrorCode;

AV_TEST("Default stream configuration is valid") {
    StreamConfig config;
    AV_CHECK(av::audio::validate(config).ok());
    AV_CHECK_EQ(config.sample_rate, std::uint32_t{48000});
    AV_CHECK_EQ(config.buffer_frames, std::uint32_t{256});
}

AV_TEST("validate accepts the boundaries of the supported ranges") {
    StreamConfig low{8000, 1, 32, SampleFormat::Int16};
    StreamConfig high{384000, 32, 2048, SampleFormat::Int32};
    AV_CHECK(av::audio::validate(low).ok());
    AV_CHECK(av::audio::validate(high).ok());
}

AV_TEST("validate rejects out-of-range sample rates, channels and buffer sizes") {
    StreamConfig rate;
    rate.sample_rate = 7999;
    AV_CHECK(av::audio::validate(rate).error().code == ErrorCode::OutOfRange);

    StreamConfig no_channels;
    no_channels.channels = 0;
    AV_CHECK(av::audio::validate(no_channels).error().code == ErrorCode::OutOfRange);

    StreamConfig too_many_channels;
    too_many_channels.channels = 33;
    AV_CHECK(av::audio::validate(too_many_channels).error().code == ErrorCode::OutOfRange);

    StreamConfig tiny_buffer;
    tiny_buffer.buffer_frames = 31;
    AV_CHECK(av::audio::validate(tiny_buffer).error().code == ErrorCode::OutOfRange);

    StreamConfig huge_buffer;
    huge_buffer.buffer_frames = 4096;
    AV_CHECK(av::audio::validate(huge_buffer).error().code == ErrorCode::OutOfRange);
}

AV_TEST("validate rejects an unknown sample format") {
    StreamConfig config;
    config.format = static_cast<SampleFormat>(200);
    AV_CHECK(av::audio::validate(config).error().code == ErrorCode::InvalidArgument);
}

AV_TEST("DeviceInfo reports direction support from channel counts") {
    DeviceInfo output_only;
    output_only.max_output_channels = 2;
    AV_CHECK(output_only.supports(Direction::Output));
    AV_CHECK(!output_only.supports(Direction::Input));
}

AV_TEST("Direction and format names are stable") {
    AV_CHECK_EQ(av::audio::to_string(Direction::Input), std::string_view("Input"));
    AV_CHECK_EQ(av::audio::to_string(SampleFormat::Int16), std::string_view("Int16"));
}

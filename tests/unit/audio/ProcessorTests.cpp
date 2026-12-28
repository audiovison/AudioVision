#include "MiniTest.hpp"
#include "av/audio/Processors.hpp"

#include <cmath>
#include <vector>

using av::audio::AudioBufferView;
using av::audio::ConstAudioBufferView;
using av::audio::TransportInfo;

AV_TEST("ToneGenerator produces the requested frequency") {
    // 1000 Hz at 48 kHz: 100 ms contains exactly 100 rising zero crossings.
    av::audio::ToneGenerator tone(1000.0, 48000.0, 0.5f);
    std::vector<float> buffer(4800 * 2);
    tone.process(AudioBufferView{buffer.data(), 2, 4800}, ConstAudioBufferView{}, TransportInfo{});

    int rising_crossings = 0;
    for (std::size_t frame = 1; frame < 4800; ++frame) {
        const float previous = buffer[(frame - 1) * 2];
        const float current = buffer[frame * 2];
        if (previous <= 0.0f && current > 0.0f) {
            ++rising_crossings;
        }
    }
    AV_CHECK(rising_crossings >= 99 && rising_crossings <= 101);
}

AV_TEST("ToneGenerator respects its amplitude and writes every channel equally") {
    av::audio::ToneGenerator tone(440.0, 48000.0, 0.25f);
    std::vector<float> buffer(512 * 2);
    tone.process(AudioBufferView{buffer.data(), 2, 512}, ConstAudioBufferView{}, TransportInfo{});

    bool within_amplitude = true;
    bool channels_match = true;
    for (std::size_t frame = 0; frame < 512; ++frame) {
        within_amplitude = within_amplitude && std::fabs(buffer[frame * 2]) <= 0.25f + 1e-6f;
        channels_match = channels_match && buffer[frame * 2] == buffer[frame * 2 + 1];
    }
    AV_CHECK(within_amplitude);
    AV_CHECK(channels_match);
}

AV_TEST("ToneGenerator phase is continuous across cycles") {
    av::audio::ToneGenerator whole(300.0, 48000.0);
    av::audio::ToneGenerator split(300.0, 48000.0);

    std::vector<float> one(1000);
    std::vector<float> two(1000);
    whole.process(AudioBufferView{one.data(), 1, 1000}, ConstAudioBufferView{}, TransportInfo{});
    split.process(AudioBufferView{two.data(), 1, 500}, ConstAudioBufferView{}, TransportInfo{});
    split.process(AudioBufferView{two.data() + 500, 1, 500}, ConstAudioBufferView{},
                  TransportInfo{});

    bool identical = true;
    for (std::size_t i = 0; i < one.size(); ++i) {
        identical = identical && std::fabs(one[i] - two[i]) < 1e-6f;
    }
    AV_CHECK(identical);
}

AV_TEST("ToneGenerator ignores an empty output view") {
    av::audio::ToneGenerator tone(440.0, 48000.0);
    tone.process(AudioBufferView{}, ConstAudioBufferView{}, TransportInfo{});
    AV_CHECK(true);
}

AV_TEST("CaptureBuffer copies frames and reports overflow when full") {
    av::audio::CaptureBuffer capture(10, 2);
    std::vector<float> input(6 * 2, 0.5f);

    capture.process(AudioBufferView{}, ConstAudioBufferView{input.data(), 2, 6}, TransportInfo{});
    AV_CHECK_EQ(capture.frames_recorded(), std::size_t{6});
    AV_CHECK(!capture.overflowed());

    capture.process(AudioBufferView{}, ConstAudioBufferView{input.data(), 2, 6}, TransportInfo{});
    AV_CHECK_EQ(capture.frames_recorded(), std::size_t{10});
    AV_CHECK(capture.overflowed());
    AV_CHECK_EQ(capture.data()[19], 0.5f);
}

AV_TEST("CaptureBuffer ignores input with the wrong channel count") {
    av::audio::CaptureBuffer capture(10, 2);
    std::vector<float> input(4, 1.0f);
    capture.process(AudioBufferView{}, ConstAudioBufferView{input.data(), 1, 4}, TransportInfo{});
    AV_CHECK_EQ(capture.frames_recorded(), std::size_t{0});
}

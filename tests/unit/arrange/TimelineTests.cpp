#include "MiniTest.hpp"
#include "av/arrange/Timeline.hpp"

#include <cmath>

using namespace av::arrange;

AV_TEST("Tempo and time signature validation") {
    AV_CHECK(is_valid_tempo(120.0));
    AV_CHECK(is_valid_tempo(20.0));
    AV_CHECK(is_valid_tempo(400.0));
    AV_CHECK(!is_valid_tempo(19.9));
    AV_CHECK(!is_valid_tempo(400.1));
    AV_CHECK(!is_valid_tempo(std::nan("")));
    AV_CHECK(is_valid_time_signature({4, 4}));
    AV_CHECK(is_valid_time_signature({6, 8}));
    AV_CHECK(!is_valid_time_signature({0, 4}));
    AV_CHECK(!is_valid_time_signature({4, 3}));
}

AV_TEST("Beats convert to frames at the tempo and sample rate") {
    // 120 BPM is 2 beats per second, so one beat is 0.5 s = 24000 frames at 48 kHz.
    AV_CHECK_EQ(beats_to_frames(1.0, 120.0, 48000), std::uint64_t{24000});
    AV_CHECK_EQ(beats_to_frames(4.0, 120.0, 48000), std::uint64_t{96000});
    AV_CHECK_EQ(beats_to_frames(0.5, 60.0, 44100), std::uint64_t{22050});
    AV_CHECK_EQ(beats_to_frames(-1.0, 120.0, 48000), std::uint64_t{0});
    AV_CHECK_EQ(beats_to_frames(1.0, 0.0, 48000), std::uint64_t{0});
}

AV_TEST("Frames convert back to beats") {
    const double beats = frames_to_beats(96000, 120.0, 48000);
    AV_CHECK(std::fabs(beats - 4.0) < 1e-9);
    AV_CHECK(std::fabs(frames_to_beats(0, 120.0, 48000)) < 1e-12);
}

AV_TEST("Bar and beat positions in 4/4") {
    const TimeSignature four_four{4, 4};
    AV_CHECK(frames_to_bar_position(0, 120.0, 48000, four_four).bar == 1);
    AV_CHECK(frames_to_bar_position(0, 120.0, 48000, four_four).beat == 1);
    // 1.5 beats in: bar 1, beat 2.
    const BarPosition mid = frames_to_bar_position(36000, 120.0, 48000, four_four);
    AV_CHECK(mid.bar == 1);
    AV_CHECK(mid.beat == 2);
    // 4 beats in: bar 2, beat 1.
    const BarPosition next = frames_to_bar_position(96000, 120.0, 48000, four_four);
    AV_CHECK(next.bar == 2);
    AV_CHECK(next.beat == 1);
}

AV_TEST("Bar and beat positions in 6/8") {
    // 6/8 has six eighth-note beats per bar, which is three quarter notes.
    // One quarter note is 2 beat units, so 2 quarters in is beat 5 of bar 1.
    const TimeSignature six_eight{6, 8};
    const BarPosition in_bar = frames_to_bar_position(48000, 120.0, 48000, six_eight);
    AV_CHECK(in_bar.bar == 1);
    AV_CHECK(in_bar.beat == 5);
    const BarPosition next_bar = frames_to_bar_position(72000, 120.0, 48000, six_eight);
    AV_CHECK(next_bar.bar == 2);
    AV_CHECK(next_bar.beat == 1);
}

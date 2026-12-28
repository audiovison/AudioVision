#include "MiniTest.hpp"
#include "av/midi/MidiMessage.hpp"
#include "av/midi/MidiParser.hpp"

#include <vector>

using namespace av::midi;

AV_TEST("Factories mask channel and data bytes") {
    const MidiMessage m = note_on(0x1F, 0xFF, 0xFF); // channel 15 after masking, data 7-bit
    AV_CHECK_EQ(int(m.status), 0x9F);
    AV_CHECK_EQ(int(m.data1), 0x7F);
    AV_CHECK_EQ(int(m.data2), 0x7F);
    AV_CHECK_EQ(int(m.length), 3);
    AV_CHECK_EQ(int(m.channel()), 15);
}

AV_TEST("Note on with velocity zero is a note off") {
    AV_CHECK(note_on(0, 60, 100).is_note_on());
    AV_CHECK(!note_on(0, 60, 0).is_note_on());
    AV_CHECK(note_on(0, 60, 0).is_note_off());
    AV_CHECK(note_off(0, 60).is_note_off());
    AV_CHECK(!note_off(0, 60).is_note_on());
}

AV_TEST("Message type and classification") {
    AV_CHECK(control_change(3, 7, 100).type() == MessageType::ControlChange);
    AV_CHECK(pitch_bend(0, 8192).type() == MessageType::PitchBend);
    AV_CHECK(realtime(0xF8).is_realtime());
    AV_CHECK(realtime(0xF8).is_system());
    AV_CHECK(!realtime(0xF8).is_channel());
    AV_CHECK(realtime(0xF8).type() == MessageType::System);
}

AV_TEST("Pitch bend splits its 14-bit value into two 7-bit bytes") {
    const MidiMessage centre = pitch_bend(0, 8192);
    AV_CHECK_EQ(int(centre.data1), 0);
    AV_CHECK_EQ(int(centre.data2), 64);
    const MidiMessage max = pitch_bend(0, 0x3FFF);
    AV_CHECK_EQ(int(max.data1), 0x7F);
    AV_CHECK_EQ(int(max.data2), 0x7F);
}

AV_TEST("Parser reads a note on and note off with running status") {
    MidiParser parser;
    // note on C4 vel 100, then running status note on E4 vel 90 (no status byte repeated), then
    // note off.
    const std::uint8_t bytes[] = {0x90, 60, 100, 64, 90, 0x80, 60, 0};
    std::vector<MidiMessage> out;
    parser.feed_all(bytes, sizeof(bytes), [&](const MidiMessage& m) { out.push_back(m); });
    AV_CHECK_EQ(out.size(), std::size_t{3});
    AV_CHECK(out[0] == note_on(0, 60, 100));
    AV_CHECK(out[1] == note_on(0, 64, 90));
    AV_CHECK(out[2] == note_off(0, 60, 0));
    AV_CHECK_EQ(parser.dropped_bytes(), std::uint64_t{0});
}

AV_TEST("Real-time bytes inside a message do not break it") {
    MidiParser parser;
    // Note on split by a timing clock (0xF8) between the note and the velocity.
    const std::uint8_t bytes[] = {0x90, 60, 0xF8, 100};
    std::vector<MidiMessage> out;
    parser.feed_all(bytes, sizeof(bytes), [&](const MidiMessage& m) { out.push_back(m); });
    AV_CHECK_EQ(out.size(), std::size_t{2});
    AV_CHECK(out[0].is_realtime());
    AV_CHECK(out[1] == note_on(0, 60, 100));
}

AV_TEST("SysEx is skipped and cancels running status") {
    MidiParser parser;
    const std::uint8_t bytes[] = {0x90, 60, 100, 0xF0, 0x7E, 0x01, 0x02, 0xF7, 0x40, 0x7F};
    std::vector<MidiMessage> out;
    parser.feed_all(bytes, sizeof(bytes), [&](const MidiMessage& m) { out.push_back(m); });
    AV_CHECK_EQ(out.size(), std::size_t{1}); // the data bytes after SysEx have no status: dropped
    AV_CHECK_EQ(parser.dropped_bytes(), std::uint64_t{2});
}

AV_TEST("Stray data bytes are dropped and counted") {
    MidiParser parser;
    const std::uint8_t bytes[] = {60, 100};
    std::vector<MidiMessage> out;
    parser.feed_all(bytes, sizeof(bytes), [&](const MidiMessage& m) { out.push_back(m); });
    AV_CHECK(out.empty());
    AV_CHECK_EQ(parser.dropped_bytes(), std::uint64_t{2});
}

AV_TEST("A new status byte abandons an incomplete message") {
    MidiParser parser;
    const std::uint8_t bytes[] = {0x90, 60, 0x80, 60, 0};
    std::vector<MidiMessage> out;
    parser.feed_all(bytes, sizeof(bytes), [&](const MidiMessage& m) { out.push_back(m); });
    AV_CHECK_EQ(out.size(), std::size_t{1});
    AV_CHECK(out[0] == note_off(0, 60, 0));
}

AV_TEST("System common messages with and without data") {
    MidiParser parser;
    const std::uint8_t bytes[] = {0xF2, 0x10, 0x01, 0xF6, 0xF4, 0x90, 60, 100};
    std::vector<MidiMessage> out;
    parser.feed_all(bytes, sizeof(bytes), [&](const MidiMessage& m) { out.push_back(m); });
    AV_CHECK_EQ(out.size(), std::size_t{3}); // song position, tune request, note on
    AV_CHECK_EQ(int(out[0].status), 0xF2);
    AV_CHECK_EQ(int(out[0].length), 3);
    AV_CHECK_EQ(int(out[1].status), 0xF6);
    AV_CHECK(out[2] == note_on(0, 60, 100));
    AV_CHECK_EQ(parser.dropped_bytes(), std::uint64_t{1}); // 0xF4 is undefined
}

AV_TEST("Parser reset clears running status and counters") {
    MidiParser parser;
    (void)parser.feed(0x90);
    (void)parser.feed(60);
    parser.reset();
    AV_CHECK(!parser.feed(100).has_value());
    AV_CHECK_EQ(parser.dropped_bytes(), std::uint64_t{1}); // no running status after reset
}

#include "MiniTest.hpp"
#include "av/midi/MidiFile.hpp"

#include <cstring>
#include <vector>

using namespace av::midi;

namespace {

MidiFile sample_file() {
    MidiFile file;
    file.format = 1;
    file.ticks_per_quarter = 480;

    MidiTrack tempo;
    MidiTrackEvent t;
    t.tick = 0;
    t.is_meta = true;
    t.meta_type = 0x51;
    t.meta_data = {0x07, 0xA1, 0x20}; // 500000 us per quarter (120 BPM)
    tempo.events.push_back(t);
    file.tracks.push_back(tempo);

    MidiTrack notes;
    MidiTrackEvent a;
    a.tick = 0;
    a.message = note_on(0, 60, 100);
    notes.events.push_back(a);
    MidiTrackEvent b;
    b.tick = 480;
    b.message = note_off(0, 60, 0);
    notes.events.push_back(b);
    MidiTrackEvent c;
    c.tick = 500;
    c.message = pitch_bend(2, 9000);
    notes.events.push_back(c);
    file.tracks.push_back(notes);
    return file;
}

} // namespace

AV_TEST("A written file parses back to the same events") {
    const MidiFile original = sample_file();
    auto bytes = write_smf(original);
    AV_CHECK(bytes.ok());
    if (!bytes.ok()) {
        return;
    }
    auto parsed = parse_smf(bytes.value());
    AV_CHECK(parsed.ok());
    if (!parsed.ok()) {
        return;
    }
    const MidiFile& file = parsed.value();
    AV_CHECK_EQ(int(file.format), 1);
    AV_CHECK_EQ(int(file.ticks_per_quarter), 480);
    AV_CHECK_EQ(file.tracks.size(), std::size_t{2});
    // Each track ends with an end-of-track meta event, which the parser keeps.
    AV_CHECK_EQ(file.tracks[0].events.size(), std::size_t{2});
    AV_CHECK(file.tracks[0].events[1].is_meta && file.tracks[0].events[1].meta_type == 0x2F);
    AV_CHECK(file.tracks[0].events[0].is_meta);
    AV_CHECK_EQ(int(file.tracks[0].events[0].meta_type), 0x51);
    AV_CHECK_EQ(file.tracks[1].events.size(), std::size_t{4}); // three messages and end of track
    AV_CHECK(file.tracks[1].events[0].message == note_on(0, 60, 100));
    AV_CHECK_EQ(file.tracks[1].events[1].tick, std::uint64_t{480});
    AV_CHECK(file.tracks[1].events[2].message == pitch_bend(2, 9000));
    AV_CHECK_EQ(file.tracks[1].events[2].tick, std::uint64_t{500});
}

AV_TEST("Parser understands running status and skips SysEx and unknown chunks") {
    // Format 0, one track: note on (running status for the next note), a SysEx, an unknown chunk.
    const std::vector<std::uint8_t> bytes = {
        'M',  'T',  'h',  'd',  0,    0,   0, 6,  0,    0,    0,    1,
        0x01, 0xE0, 'X',  'Y',  'Z',  'W', 0, 0,  0,    2,    0xAA, 0xBB,
        'M',  'T',  'r',  'k',  0,    0,   0, 16, 0x00, 0x90, 60,   100, // delta 0, note on
        0x10, 64,   90,               // delta 16, running status note on
        0x00, 0xF0, 0x02, 0x7E, 0xF7, // delta 0, SysEx (skipped)
        0x00, 0xFF, 0x2F, 0x00,       // end of track
    };
    auto parsed = parse_smf(bytes);
    AV_CHECK(parsed.ok());
    if (parsed.ok()) {
        const auto& events = parsed.value().tracks[0].events;
        AV_CHECK_EQ(events.size(), std::size_t{3}); // two notes and end of track
        AV_CHECK_EQ(events[1].tick, std::uint64_t{16});
        AV_CHECK(events[1].message == note_on(0, 64, 90));
    }
}

AV_TEST("Parser rejects a missing header") {
    const std::vector<std::uint8_t> bytes = {'R', 'I', 'F', 'F', 0, 0, 0, 6, 0, 0, 0, 0, 0, 96};
    auto parsed = parse_smf(bytes);
    AV_CHECK(!parsed.ok());
    AV_CHECK(parsed.error().code == av::core::ErrorCode::ParseError);
}

AV_TEST("Parser rejects SMPTE timing as unsupported") {
    const std::vector<std::uint8_t> bytes = {'M', 'T', 'h', 'd', 0, 0,    0,
                                             6,   0,   0,   0,   0, 0xE7, 0x28};
    auto parsed = parse_smf(bytes);
    AV_CHECK(!parsed.ok());
    AV_CHECK(parsed.error().code == av::core::ErrorCode::Unsupported);
}

AV_TEST("Parser rejects a truncated track without reading past the end") {
    std::vector<std::uint8_t> bytes = {'M',  'T', 'h', 'd', 0,   0, 0, 6, 0,  1,    0,    1, 0x01,
                                       0xE0, 'M', 'T', 'r', 'k', 0, 0, 0, 10, 0x00, 0x90, 60};
    auto parsed = parse_smf(bytes);
    AV_CHECK(!parsed.ok());
}

AV_TEST("Parser rejects a data byte with no running status") {
    const std::vector<std::uint8_t> bytes = {'M', 'T', 'h', 'd',  0,    0,   0,   6,    0,
                                             0,   0,   1,   0x01, 0xE0, 'M', 'T', 'r',  'k',
                                             0,   0,   0,   5,    0x00, 60,  100, 0x00, 0x2F};
    auto parsed = parse_smf(bytes);
    AV_CHECK(!parsed.ok());
}

AV_TEST("Parser rejects a file that is larger than the limit") {
    std::vector<std::uint8_t> bytes(kMaxSmfBytes + 1, 0);
    auto parsed = parse_smf(bytes);
    AV_CHECK(!parsed.ok());
    AV_CHECK(parsed.error().code == av::core::ErrorCode::OutOfRange);
}

AV_TEST("Writer rejects unsorted events and non-channel messages") {
    MidiFile file;
    MidiTrack track;
    MidiTrackEvent late;
    late.tick = 100;
    late.message = note_on(0, 60, 100);
    MidiTrackEvent early;
    early.tick = 50;
    early.message = note_off(0, 60);
    track.events = {late, early};
    file.tracks.push_back(track);
    auto unsorted = write_smf(file);
    AV_CHECK(!unsorted.ok());
    AV_CHECK(unsorted.error().code == av::core::ErrorCode::InvalidArgument);

    MidiFile bad;
    MidiTrack bad_track;
    MidiTrackEvent clock;
    clock.tick = 0;
    clock.message = realtime(0xF8);
    bad_track.events = {clock};
    bad.tracks.push_back(bad_track);
    AV_CHECK(!write_smf(bad).ok());
}

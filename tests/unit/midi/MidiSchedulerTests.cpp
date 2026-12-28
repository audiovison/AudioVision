#include "MiniTest.hpp"
#include "av/midi/MidiClock.hpp"
#include "av/midi/MidiScheduler.hpp"

#include <limits>
#include <vector>

using namespace av::midi;

namespace {

struct RecordingSink final : MidiEventSink {
    struct Entry {
        std::size_t offset = 0;
        MidiMessage message{};
    };
    std::vector<Entry> entries;
    void on_midi(std::size_t frame_offset, const MidiMessage& message) noexcept override {
        entries.push_back({frame_offset, message});
    }
};

} // namespace

AV_TEST("Scheduler delivers events at their sample offset within a block") {
    MidiEventScheduler scheduler;
    AV_CHECK(scheduler.push(10, note_on(0, 60, 100)).ok());
    AV_CHECK(scheduler.push(40, note_off(0, 60)).ok());

    RecordingSink sink;
    scheduler.process(0, 64, sink);
    AV_CHECK_EQ(sink.entries.size(), std::size_t{2});
    AV_CHECK_EQ(sink.entries[0].offset, std::size_t{10});
    AV_CHECK_EQ(sink.entries[1].offset, std::size_t{40});
    AV_CHECK(sink.entries[0].message == note_on(0, 60, 100));
}

AV_TEST("An event beyond the block is held and delivered in the right later block") {
    MidiEventScheduler scheduler;
    AV_CHECK(scheduler.push(100, note_on(0, 64, 90)).ok());

    RecordingSink first;
    scheduler.process(0, 64, first);
    AV_CHECK(first.entries.empty());

    RecordingSink second;
    scheduler.process(64, 64, second);
    AV_CHECK_EQ(second.entries.size(), std::size_t{1});
    AV_CHECK_EQ(second.entries[0].offset, std::size_t{36}); // 100 - 64
    AV_CHECK_EQ(scheduler.delivered_events(), std::uint64_t{1});
    AV_CHECK_EQ(scheduler.late_events(), std::uint64_t{0});
}

AV_TEST("Overdue events are delivered at offset zero and counted as late") {
    MidiEventScheduler scheduler;
    AV_CHECK(scheduler.push(5, note_on(0, 60, 100)).ok());
    RecordingSink sink;
    scheduler.process(64, 64, sink); // the event belongs to an earlier block
    AV_CHECK_EQ(sink.entries.size(), std::size_t{1});
    AV_CHECK_EQ(sink.entries[0].offset, std::size_t{0});
    AV_CHECK_EQ(scheduler.late_events(), std::uint64_t{1});
}

AV_TEST("Scheduler rejects events pushed out of frame order") {
    MidiEventScheduler scheduler;
    AV_CHECK(scheduler.push(100, note_on(0, 60, 100)).ok());
    const auto status = scheduler.push(50, note_on(0, 61, 100));
    AV_CHECK(!status.ok());
    AV_CHECK(status.error().code == av::core::ErrorCode::InvalidArgument);
}

AV_TEST("Scheduler reports ResourceExhausted when its queue is full") {
    MidiEventScheduler scheduler(2);
    AV_CHECK(scheduler.push(1, note_on(0, 60, 100)).ok());
    AV_CHECK(scheduler.push(2, note_on(0, 61, 100)).ok());
    const auto full = scheduler.push(3, note_on(0, 62, 100));
    AV_CHECK(!full.ok());
    AV_CHECK(full.error().code == av::core::ErrorCode::ResourceExhausted);
}

AV_TEST("Clock at 120 BPM and 48 kHz sends 24 pulses per half second") {
    MidiClockGenerator clock(48000.0, 120.0);
    RecordingSink sink;
    clock.start();
    // 1 second in blocks of 256 frames.
    for (int block = 0; block < 48000 / 256 + 1; ++block) {
        clock.advance(256, sink);
    }
    std::size_t pulses = 0;
    bool started = false;
    for (const auto& e : sink.entries) {
        if (e.message.status == 0xFA) {
            started = true;
        }
        if (e.message.status == 0xF8) {
            ++pulses;
        }
    }
    AV_CHECK(started);
    // 120 BPM = 2 quarter notes per second = 48 pulses per second, counted over 1 second plus one
    // block.
    AV_CHECK(pulses >= 48 && pulses <= 49);
}

AV_TEST("Clock sends start, ticks, then stop, and is silent when stopped") {
    MidiClockGenerator clock(48000.0, 120.0);
    RecordingSink sink;
    clock.advance(1000, sink);
    AV_CHECK(sink.entries.empty()); // not running yet

    clock.start();
    clock.advance(256, sink);
    AV_CHECK(!sink.entries.empty());
    AV_CHECK_EQ(int(sink.entries.front().message.status), 0xFA);
    AV_CHECK_EQ(sink.entries.front().offset, std::size_t{0});

    clock.stop();
    sink.entries.clear();
    clock.advance(256, sink);
    AV_CHECK_EQ(sink.entries.size(), std::size_t{1});
    AV_CHECK_EQ(int(sink.entries[0].message.status), 0xFC);

    sink.entries.clear();
    clock.advance(4800, sink);
    AV_CHECK(sink.entries.empty());
}

AV_TEST("Clock ignores invalid tempo values") {
    MidiClockGenerator clock(48000.0, 120.0);
    clock.set_bpm(0.0);
    clock.set_bpm(-5.0);
    clock.set_bpm(std::numeric_limits<double>::infinity());
    AV_CHECK(clock.bpm() == 120.0);
    clock.set_bpm(90.0);
    AV_CHECK(clock.bpm() == 90.0);
}

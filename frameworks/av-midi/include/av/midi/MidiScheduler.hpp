#pragma once

#include "av/core/Result.hpp"
#include "av/core/SpscQueue.hpp"
#include "av/midi/MidiEvent.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>

namespace av::midi {

// Delivers timed MIDI events to a sink, sample-accurately, one audio block at a time.
//
// Threading: push() is called from the control thread (serialised internally). process() is
// called only from the audio thread. Events must be pushed in non-decreasing frame order.
//
// Real-time behaviour: process() does not allocate, lock or block. An event that is already
// overdue when its block runs is delivered at offset 0 and counted in late_events().
class MidiEventScheduler {
public:
    explicit MidiEventScheduler(std::size_t capacity = 1024);
    MidiEventScheduler(const MidiEventScheduler&) = delete;
    MidiEventScheduler& operator=(const MidiEventScheduler&) = delete;

    // Control thread. Fails with InvalidArgument when the frame is before the previous push,
    // and ResourceExhausted when the queue is full.
    [[nodiscard]] av::core::Status push(std::uint64_t frame, const MidiMessage& message);

    // Audio thread. Delivers every event whose frame is before `block_start + frames`.
    void process(std::uint64_t block_start, std::size_t frames, MidiEventSink& sink) noexcept;

    // Drops events that are still queued (control thread, while the audio thread is idle).
    void clear() noexcept;

    [[nodiscard]] std::uint64_t delivered_events() const noexcept {
        return delivered_.load(std::memory_order_acquire);
    }
    [[nodiscard]] std::uint64_t late_events() const noexcept {
        return late_.load(std::memory_order_acquire);
    }

private:
    av::core::SpscQueue<TimedMidiEvent> queue_;
    std::mutex push_mutex_;
    std::uint64_t last_pushed_frame_ = 0;
    bool has_pushed_ = false;

    // Audio-thread state: one lookahead event that belongs to a later block.
    TimedMidiEvent pending_{};
    bool has_pending_ = false;

    std::atomic<std::uint64_t> delivered_{0};
    std::atomic<std::uint64_t> late_{0};
};

} // namespace av::midi

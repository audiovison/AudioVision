#include "av/midi/MidiScheduler.hpp"

namespace av::midi {

MidiEventScheduler::MidiEventScheduler(std::size_t capacity) : queue_(capacity) {}

av::core::Status MidiEventScheduler::push(std::uint64_t frame, const MidiMessage& message) {
    std::lock_guard lock(push_mutex_);
    if (has_pushed_ && frame < last_pushed_frame_) {
        return av::core::Error{av::core::ErrorCode::InvalidArgument,
                               "MIDI events must be pushed in non-decreasing frame order"};
    }
    if (!queue_.try_push(TimedMidiEvent{frame, message})) {
        return av::core::Error{av::core::ErrorCode::ResourceExhausted,
                               "the MIDI event queue is full"};
    }
    last_pushed_frame_ = frame;
    has_pushed_ = true;
    return std::monostate{};
}

void MidiEventScheduler::process(std::uint64_t block_start, std::size_t frames,
                                 MidiEventSink& sink) noexcept {
    const std::uint64_t block_end = block_start + frames;
    while (true) {
        if (!has_pending_) {
            if (!queue_.try_pop(pending_)) {
                break;
            }
            has_pending_ = true;
        }
        if (pending_.frame >= block_end) {
            break; // belongs to a later block; keep it as the lookahead
        }
        std::size_t offset = 0;
        if (pending_.frame >= block_start) {
            offset = static_cast<std::size_t>(pending_.frame - block_start);
        } else {
            late_.fetch_add(1, std::memory_order_relaxed);
        }
        sink.on_midi(offset, pending_.message);
        delivered_.fetch_add(1, std::memory_order_relaxed);
        has_pending_ = false;
    }
}

void MidiEventScheduler::clear() noexcept {
    std::lock_guard lock(push_mutex_);
    TimedMidiEvent discard{};
    while (queue_.try_pop(discard)) {
    }
    has_pending_ = false;
    has_pushed_ = false;
}

} // namespace av::midi

#pragma once

#include "av/midi/MidiMessage.hpp"

#include <cstddef>
#include <cstdint>

namespace av::midi {

// A message scheduled at an absolute sample position on the audio timeline.
struct TimedMidiEvent {
    std::uint64_t frame = 0;
    MidiMessage message{};
};

// Receives MIDI messages from the audio thread, positioned inside the current block.
// This is the integration point for instruments and other MIDI consumers (M10 and later).
//
// Implementations must follow the real-time rules: no allocation, no blocking, no I/O.
class MidiEventSink {
public:
    MidiEventSink() = default;
    MidiEventSink(const MidiEventSink&) = delete;
    MidiEventSink& operator=(const MidiEventSink&) = delete;
    virtual ~MidiEventSink() = default;

    // `frame_offset` is the position inside the block, from 0 to frames - 1.
    virtual void on_midi(std::size_t frame_offset, const MidiMessage& message) noexcept = 0;
};

} // namespace av::midi

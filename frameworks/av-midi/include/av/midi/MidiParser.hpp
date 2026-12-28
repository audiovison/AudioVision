#pragma once

#include "av/midi/MidiMessage.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>

namespace av::midi {

// Byte-stream parser for MIDI 1.0 on the wire.
//
// Handles running status, real-time bytes that may appear between any two bytes of another
// message, and SysEx (skipped, not returned). Malformed input is recovered from: stray data bytes
// are counted as dropped and an incomplete message is abandoned when a new status byte arrives.
//
// feed() does no allocation and never throws, so it is safe on the real-time thread.
class MidiParser {
public:
    // Feeds one byte. Returns a message when this byte completes one.
    [[nodiscard]] std::optional<MidiMessage> feed(std::uint8_t byte) noexcept;

    // Feeds a span of bytes and calls `on_message` for each complete message.
    template <class Callback>
    void feed_all(const std::uint8_t* bytes, std::size_t count, Callback&& on_message) {
        for (std::size_t i = 0; i < count; ++i) {
            if (auto message = feed(bytes[i])) {
                on_message(*message);
            }
        }
    }

    void reset() noexcept;

    // Data bytes that arrived with no usable status, and undefined status bytes.
    [[nodiscard]] std::uint64_t dropped_bytes() const noexcept { return dropped_; }

private:
    std::optional<MidiMessage> complete_message() noexcept;

    std::uint8_t status_ = 0; // current channel or system common status; 0 when none
    std::uint8_t data_[2] = {0, 0};
    std::size_t received_ = 0; // data bytes received for the current message
    std::size_t expected_ = 0; // data bytes the current status needs
    bool in_sysex_ = false;
    std::uint64_t dropped_ = 0;
};

} // namespace av::midi

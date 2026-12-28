#pragma once

#include <cstdint>

namespace av::midi {

// MIDI 1.0 status classes for channel messages (high nibble of the status byte).
enum class MessageType : std::uint8_t {
    NoteOff = 0x80,
    NoteOn = 0x90,
    PolyPressure = 0xA0,
    ControlChange = 0xB0,
    ProgramChange = 0xC0,
    ChannelPressure = 0xD0,
    PitchBend = 0xE0,
    System = 0xF0,
};

// A complete MIDI message. Plain data, copyable and safe on the real-time thread.
// Data bytes are always 7-bit (0..127). `length` is the number of valid bytes (1 to 3).
struct MidiMessage {
    std::uint8_t status = 0;
    std::uint8_t data1 = 0;
    std::uint8_t data2 = 0;
    std::uint8_t length = 0;

    [[nodiscard]] bool is_channel() const noexcept { return status >= 0x80 && status < 0xF0; }
    [[nodiscard]] bool is_system() const noexcept { return status >= 0xF0; }
    [[nodiscard]] bool is_realtime() const noexcept { return status >= 0xF8; }

    // Class of a channel message. System messages return MessageType::System.
    [[nodiscard]] MessageType type() const noexcept;
    // Channel 0..15 for channel messages, 0 otherwise.
    [[nodiscard]] std::uint8_t channel() const noexcept {
        return is_channel() ? (status & 0x0F) : 0;
    }

    // Note on with velocity 0 is a note off by MIDI convention.
    [[nodiscard]] bool is_note_on() const noexcept {
        return type() == MessageType::NoteOn && data2 > 0;
    }
    [[nodiscard]] bool is_note_off() const noexcept {
        return type() == MessageType::NoteOff || (type() == MessageType::NoteOn && data2 == 0);
    }

    friend bool operator==(const MidiMessage& a, const MidiMessage& b) noexcept {
        return a.status == b.status && a.data1 == b.data1 && a.data2 == b.data2 &&
               a.length == b.length;
    }
};

// Factories. Channel is masked to 0..15 and data bytes to 0..127.
[[nodiscard]] MidiMessage note_on(std::uint8_t channel, std::uint8_t note,
                                  std::uint8_t velocity) noexcept;
[[nodiscard]] MidiMessage note_off(std::uint8_t channel, std::uint8_t note,
                                   std::uint8_t velocity = 0) noexcept;
[[nodiscard]] MidiMessage control_change(std::uint8_t channel, std::uint8_t controller,
                                         std::uint8_t value) noexcept;
// `value` is 14-bit (0..16383), centre is 8192.
[[nodiscard]] MidiMessage pitch_bend(std::uint8_t channel, std::uint16_t value) noexcept;
// Single-byte real-time message such as 0xF8 (clock), 0xFA (start), 0xFC (stop).
[[nodiscard]] MidiMessage realtime(std::uint8_t status) noexcept;

inline constexpr std::uint8_t kClockStatus = 0xF8;
inline constexpr std::uint8_t kStartStatus = 0xFA;
inline constexpr std::uint8_t kContinueStatus = 0xFB;
inline constexpr std::uint8_t kStopStatus = 0xFC;

} // namespace av::midi

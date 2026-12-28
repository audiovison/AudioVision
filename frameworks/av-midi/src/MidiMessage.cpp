#include "av/midi/MidiMessage.hpp"

namespace av::midi {

namespace {
constexpr std::uint8_t kDataMask = 0x7F;
constexpr std::uint8_t kChannelMask = 0x0F;

std::uint8_t data7(std::uint8_t value) noexcept {
    return static_cast<std::uint8_t>(value & kDataMask);
}
} // namespace

MessageType MidiMessage::type() const noexcept {
    if (!is_channel()) {
        return MessageType::System;
    }
    return static_cast<MessageType>(status & 0xF0);
}

MidiMessage note_on(std::uint8_t channel, std::uint8_t note, std::uint8_t velocity) noexcept {
    return MidiMessage{static_cast<std::uint8_t>(0x90 | (channel & kChannelMask)), data7(note),
                       data7(velocity), 3};
}

MidiMessage note_off(std::uint8_t channel, std::uint8_t note, std::uint8_t velocity) noexcept {
    return MidiMessage{static_cast<std::uint8_t>(0x80 | (channel & kChannelMask)), data7(note),
                       data7(velocity), 3};
}

MidiMessage control_change(std::uint8_t channel, std::uint8_t controller,
                           std::uint8_t value) noexcept {
    return MidiMessage{static_cast<std::uint8_t>(0xB0 | (channel & kChannelMask)),
                       data7(controller), data7(value), 3};
}

MidiMessage pitch_bend(std::uint8_t channel, std::uint16_t value) noexcept {
    const std::uint16_t v = static_cast<std::uint16_t>(value & 0x3FFF);
    return MidiMessage{static_cast<std::uint8_t>(0xE0 | (channel & kChannelMask)),
                       data7(static_cast<std::uint8_t>(v & kDataMask)),
                       static_cast<std::uint8_t>(v >> 7), 3};
}

MidiMessage realtime(std::uint8_t status) noexcept {
    return MidiMessage{status, 0, 0, 1};
}

} // namespace av::midi

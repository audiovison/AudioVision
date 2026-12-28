#include "av/midi/MidiParser.hpp"

namespace av::midi {

namespace {

// Number of data bytes that follow a status byte. Returns 0 for undefined status bytes.
std::size_t data_bytes_for(std::uint8_t status) noexcept {
    switch (status & 0xF0) {
    case 0x80:
    case 0x90:
    case 0xA0:
    case 0xB0:
    case 0xE0:
        return 2;
    case 0xC0:
    case 0xD0:
        return 1;
    default:
        break;
    }
    switch (status) {
    case 0xF1: // MIDI time code quarter frame
    case 0xF3: // song select
        return 1;
    case 0xF2: // song position pointer
        return 2;
    default: // tune request (0xF6) and undefined bytes take no data
        return 0;
    }
}

bool is_channel_status(std::uint8_t byte) noexcept {
    return byte >= 0x80 && byte < 0xF0;
}

// Defined system common messages. 0xF4 and 0xF5 are undefined and must not be treated as messages.
bool is_system_common(std::uint8_t byte) noexcept {
    return byte == 0xF1 || byte == 0xF2 || byte == 0xF3 || byte == 0xF6;
}

} // namespace

std::optional<MidiMessage> MidiParser::feed(std::uint8_t byte) noexcept {
    // Real-time bytes may appear anywhere, including inside a message or SysEx. They never
    // change the running status or the partial message.
    if (byte >= 0xF8) {
        return realtime(byte);
    }

    if (in_sysex_) {
        if (byte == 0xF7) {
            in_sysex_ = false;
            return std::nullopt;
        }
        if ((byte & 0x80) == 0) {
            return std::nullopt; // SysEx payload is skipped
        }
        // Any other status byte ends the SysEx without an end marker. Handle it normally below.
        in_sysex_ = false;
    }

    if (byte & 0x80) {
        if (byte == 0xF0) {
            // SysEx cancels running status and any partial message.
            in_sysex_ = true;
            status_ = 0;
            received_ = expected_ = 0;
            return std::nullopt;
        }
        if (is_channel_status(byte)) {
            status_ = byte;
            expected_ = data_bytes_for(byte);
            received_ = 0;
            return std::nullopt;
        }
        if (is_system_common(byte)) {
            status_ = byte;
            expected_ = data_bytes_for(byte);
            received_ = 0;
            if (expected_ == 0) {
                status_ = 0; // tune request: complete immediately, no running status
                return MidiMessage{byte, 0, 0, 1};
            }
            return std::nullopt;
        }
        if (byte == 0xF7) {
            // Stray end-of-SysEx outside a SysEx: ignore.
            return std::nullopt;
        }
        // Undefined status bytes (0xF4, 0xF5) cancel running status.
        status_ = 0;
        received_ = expected_ = 0;
        ++dropped_;
        return std::nullopt;
    }

    // Data byte.
    if (status_ == 0 || expected_ == 0) {
        ++dropped_;
        return std::nullopt;
    }
    data_[received_++] = byte & 0x7F;
    if (received_ < expected_) {
        return std::nullopt;
    }
    return complete_message();
}

std::optional<MidiMessage> MidiParser::complete_message() noexcept {
    MidiMessage message{};
    message.status = status_;
    message.data1 = data_[0];
    message.data2 = data_[1];
    message.length = static_cast<std::uint8_t>(1 + expected_);
    received_ = 0;
    if (is_system_common(status_)) {
        status_ = 0; // system common messages do not set running status
    }
    // Channel messages keep status_ so the next data bytes use running status.
    return message;
}

void MidiParser::reset() noexcept {
    status_ = 0;
    data_[0] = data_[1] = 0;
    received_ = expected_ = 0;
    in_sysex_ = false;
    dropped_ = 0;
}

} // namespace av::midi

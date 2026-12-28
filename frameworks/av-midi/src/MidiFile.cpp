#include "av/midi/MidiFile.hpp"

#include <algorithm>
#include <cstring>
#include <limits>
#include <string>

namespace av::midi {

namespace {

using av::core::Error;
using av::core::ErrorCode;
using av::core::Result;

Error parse_error(const char* what) {
    return Error{ErrorCode::ParseError, std::string("MIDI file: ") + what};
}

class Reader {
public:
    explicit Reader(std::span<const std::uint8_t> bytes) : bytes_(bytes) {}

    [[nodiscard]] std::size_t position() const noexcept { return pos_; }
    [[nodiscard]] std::size_t remaining() const noexcept { return bytes_.size() - pos_; }
    [[nodiscard]] bool at_end() const noexcept { return pos_ >= bytes_.size(); }

    Result<std::uint8_t> u8() {
        if (at_end()) {
            return parse_error("unexpected end of data");
        }
        return bytes_[pos_++];
    }

    Result<std::uint32_t> u32() {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            auto byte = u8();
            if (!byte.ok()) {
                return byte.error();
            }
            value = (value << 8) | byte.value();
        }
        return value;
    }

    Result<std::uint16_t> u16() {
        auto hi = u8();
        if (!hi.ok()) {
            return hi.error();
        }
        auto lo = u8();
        if (!lo.ok()) {
            return lo.error();
        }
        return static_cast<std::uint16_t>((hi.value() << 8) | lo.value());
    }

    // Variable-length quantity: up to four bytes, 28 bits.
    Result<std::uint32_t> vlq() {
        std::uint32_t value = 0;
        for (int i = 0; i < 4; ++i) {
            auto byte = u8();
            if (!byte.ok()) {
                return byte.error();
            }
            value = (value << 7) | (byte.value() & 0x7F);
            if ((byte.value() & 0x80) == 0) {
                return value;
            }
        }
        return parse_error("variable-length value is too long");
    }

    Result<std::span<const std::uint8_t>> take(std::size_t count) {
        if (count > remaining()) {
            return parse_error("chunk or event runs past the end of data");
        }
        auto view = bytes_.subspan(pos_, count);
        pos_ += count;
        return view;
    }

    void skip_to(std::size_t position) { pos_ = position; }

private:
    std::span<const std::uint8_t> bytes_;
    std::size_t pos_ = 0;
};

// Number of data bytes after a channel status byte.
std::size_t channel_data_bytes(std::uint8_t status) noexcept {
    const std::uint8_t kind = status & 0xF0;
    return (kind == 0xC0 || kind == 0xD0) ? 1 : 2;
}

Result<MidiTrack> parse_track(Reader& reader, std::size_t track_end) {
    MidiTrack track;
    std::uint64_t tick = 0;
    std::uint8_t running = 0;

    while (reader.position() < track_end) {
        auto delta = reader.vlq();
        if (!delta.ok()) {
            return delta.error();
        }
        tick += delta.value();

        auto first = reader.u8();
        if (!first.ok()) {
            return first.error();
        }
        std::uint8_t status = first.value();

        if (track.events.size() >= kMaxSmfEventsPerTrack) {
            return Error{ErrorCode::OutOfRange, "MIDI file: too many events in one track"};
        }

        if (status == 0xFF) { // meta event
            auto type = reader.u8();
            if (!type.ok()) {
                return type.error();
            }
            auto length = reader.vlq();
            if (!length.ok()) {
                return length.error();
            }
            if (length.value() > kMaxSmfMetaBytes) {
                return Error{ErrorCode::OutOfRange, "MIDI file: meta event is too large"};
            }
            auto data = reader.take(length.value());
            if (!data.ok()) {
                return data.error();
            }
            MidiTrackEvent event;
            event.tick = tick;
            event.is_meta = true;
            event.meta_type = type.value();
            event.meta_data.assign(data.value().begin(), data.value().end());
            track.events.push_back(std::move(event));
            running = 0;
            if (type.value() == 0x2F) { // end of track
                break;
            }
            continue;
        }

        if (status == 0xF0 || status == 0xF7) { // SysEx: skipped
            auto length = reader.vlq();
            if (!length.ok()) {
                return length.error();
            }
            auto data = reader.take(length.value());
            if (!data.ok()) {
                return data.error();
            }
            running = 0;
            continue;
        }

        // `first` is either a status byte (which sets running status) or, when running status is
        // in effect, the first data byte of the message.
        std::uint8_t data[2] = {0, 0};
        std::size_t have = 0;
        if (first.value() & 0x80) {
            if (first.value() < 0x80 || first.value() >= 0xF0) {
                return parse_error("unsupported status byte in a track");
            }
            running = first.value();
            status = running;
        } else {
            if (running == 0) {
                return parse_error("data byte without running status");
            }
            status = running;
            data[0] = first.value();
            have = 1;
        }

        const std::size_t needed = channel_data_bytes(status);
        for (; have < needed; ++have) {
            auto byte = reader.u8();
            if (!byte.ok()) {
                return byte.error();
            }
            if (byte.value() & 0x80) {
                return parse_error("status byte inside a channel message");
            }
            data[have] = byte.value();
        }

        MidiTrackEvent event;
        event.tick = tick;
        event.message.status = status;
        event.message.data1 = data[0];
        event.message.data2 = needed == 2 ? data[1] : 0;
        event.message.length = static_cast<std::uint8_t>(1 + needed);
        track.events.push_back(event);
    }
    return track;
}

void put_u16(std::vector<std::uint8_t>& out, std::uint16_t value) {
    out.push_back(static_cast<std::uint8_t>(value >> 8));
    out.push_back(static_cast<std::uint8_t>(value & 0xFF));
}

void put_u32(std::vector<std::uint8_t>& out, std::uint32_t value) {
    for (int shift = 24; shift >= 0; shift -= 8) {
        out.push_back(static_cast<std::uint8_t>((value >> shift) & 0xFF));
    }
}

void put_vlq(std::vector<std::uint8_t>& out, std::uint32_t value) {
    std::uint8_t bytes[4];
    int count = 0;
    do {
        bytes[count++] = static_cast<std::uint8_t>(value & 0x7F);
        value >>= 7;
    } while (value != 0);
    for (int i = count - 1; i >= 0; --i) {
        out.push_back(static_cast<std::uint8_t>(bytes[i] | (i > 0 ? 0x80 : 0)));
    }
}

} // namespace

Result<MidiFile> parse_smf(std::span<const std::uint8_t> bytes) {
    if (bytes.size() > kMaxSmfBytes) {
        return Error{ErrorCode::OutOfRange, "MIDI file is larger than the supported limit"};
    }
    Reader reader(bytes);

    auto magic = reader.take(4);
    if (!magic.ok()) {
        return magic.error();
    }
    if (std::memcmp(magic.value().data(), "MThd", 4) != 0) {
        return parse_error("missing MThd header");
    }
    auto header_length = reader.u32();
    if (!header_length.ok()) {
        return header_length.error();
    }
    if (header_length.value() < 6) {
        return parse_error("header is too short");
    }
    auto format = reader.u16();
    auto track_count = reader.u16();
    auto division = reader.u16();
    if (!format.ok() || !track_count.ok() || !division.ok()) {
        return parse_error("truncated header");
    }
    if (header_length.value() > 6) {
        auto extra = reader.take(header_length.value() - 6);
        if (!extra.ok()) {
            return extra.error();
        }
    }

    if (format.value() > 1) {
        return Error{ErrorCode::Unsupported, "MIDI file: only format 0 and 1 are supported"};
    }
    if (division.value() & 0x8000) {
        return Error{ErrorCode::Unsupported, "MIDI file: SMPTE time division is not supported"};
    }
    if (division.value() == 0) {
        return parse_error("ticks per quarter note must be positive");
    }
    if (track_count.value() > kMaxSmfTracks) {
        return Error{ErrorCode::OutOfRange, "MIDI file: too many tracks"};
    }
    if (format.value() == 0 && track_count.value() != 1) {
        return parse_error("format 0 must contain exactly one track");
    }

    MidiFile file;
    file.format = format.value();
    file.ticks_per_quarter = division.value();

    std::uint16_t parsed = 0;
    while (parsed < track_count.value()) {
        if (reader.at_end()) {
            return parse_error("fewer tracks than the header declares");
        }
        auto id = reader.take(4);
        if (!id.ok()) {
            return id.error();
        }
        auto length = reader.u32();
        if (!length.ok()) {
            return length.error();
        }
        auto body = reader.take(length.value());
        if (!body.ok()) {
            return body.error();
        }
        if (std::memcmp(id.value().data(), "MTrk", 4) != 0) {
            continue; // unknown chunk: skipped
        }
        Reader track_reader(body.value());
        auto track = parse_track(track_reader, body.value().size());
        if (!track.ok()) {
            return track.error();
        }
        file.tracks.push_back(std::move(track).value());
        ++parsed;
    }
    return file;
}

Result<std::vector<std::uint8_t>> write_smf(const MidiFile& file) {
    using av::core::Error;
    if (file.format > 1) {
        return Error{ErrorCode::Unsupported, "MIDI file: only format 0 and 1 can be written"};
    }
    if (file.ticks_per_quarter == 0 || (file.ticks_per_quarter & 0x8000)) {
        return Error{ErrorCode::InvalidArgument,
                     "MIDI file: ticks per quarter must be in 1..32767"};
    }
    if (file.tracks.size() > kMaxSmfTracks || (file.format == 0 && file.tracks.size() != 1)) {
        return Error{ErrorCode::InvalidArgument, "MIDI file: invalid track count for the format"};
    }

    std::vector<std::uint8_t> out;
    out.insert(out.end(), {'M', 'T', 'h', 'd'});
    put_u32(out, 6);
    put_u16(out, file.format);
    put_u16(out, static_cast<std::uint16_t>(file.tracks.size()));
    put_u16(out, file.ticks_per_quarter);

    for (const MidiTrack& track : file.tracks) {
        std::vector<std::uint8_t> body;
        std::uint64_t previous = 0;
        for (const MidiTrackEvent& event : track.events) {
            if (event.tick < previous) {
                return Error{ErrorCode::InvalidArgument, "MIDI file: events must be in tick order"};
            }
            if (event.tick - previous > 0x0FFFFFFF) {
                return Error{ErrorCode::OutOfRange,
                             "MIDI file: delta time exceeds the format limit"};
            }
            put_vlq(body, static_cast<std::uint32_t>(event.tick - previous));
            previous = event.tick;

            if (event.is_meta) {
                if (event.meta_data.size() > kMaxSmfMetaBytes) {
                    return Error{ErrorCode::OutOfRange, "MIDI file: meta event is too large"};
                }
                body.push_back(0xFF);
                body.push_back(event.meta_type);
                put_vlq(body, static_cast<std::uint32_t>(event.meta_data.size()));
                body.insert(body.end(), event.meta_data.begin(), event.meta_data.end());
                continue;
            }
            const MidiMessage& m = event.message;
            if (!m.is_channel() || m.length < 2 || m.length > 3) {
                return Error{ErrorCode::InvalidArgument,
                             "MIDI file: only 2 or 3 byte channel messages are written"};
            }
            body.push_back(m.status);
            body.push_back(m.data1);
            if (m.length == 3) {
                body.push_back(m.data2);
            }
        }
        // End of track: a zero delta followed by the end-of-track meta event.
        put_vlq(body, 0);
        body.insert(body.end(), {0xFF, 0x2F, 0x00});

        out.insert(out.end(), {'M', 'T', 'r', 'k'});
        put_u32(out, static_cast<std::uint32_t>(body.size()));
        out.insert(out.end(), body.begin(), body.end());
    }
    return out;
}

} // namespace av::midi

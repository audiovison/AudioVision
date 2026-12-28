#pragma once

#include "av/core/Result.hpp"
#include "av/midi/MidiMessage.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace av::midi {

// One entry of a track: a channel message, or a meta event (tempo, end of track, text...).
struct MidiTrackEvent {
    std::uint64_t tick = 0; // absolute tick from the start of the track
    bool is_meta = false;
    MidiMessage message{}; // valid when !is_meta
    std::uint8_t meta_type = 0;
    std::vector<std::uint8_t> meta_data; // valid when is_meta
};

struct MidiTrack {
    std::vector<MidiTrackEvent> events;
};

// Standard MIDI File contents. Only ticks-per-quarter-note timing is supported (not SMPTE).
struct MidiFile {
    std::uint16_t format = 1; // 0 or 1
    std::uint16_t ticks_per_quarter = 480;
    std::vector<MidiTrack> tracks;
};

// Limits protect against hostile or corrupt input.
inline constexpr std::size_t kMaxSmfBytes = 16 * 1024 * 1024;
inline constexpr std::size_t kMaxSmfTracks = 256;
inline constexpr std::size_t kMaxSmfEventsPerTrack = 1u << 20;
inline constexpr std::size_t kMaxSmfMetaBytes = 64 * 1024;

// Parses a Standard MIDI File (SMF format 0 or 1). Running status, SysEx (skipped) and unknown
// chunks (skipped) are handled. Returns ParseError for malformed data, Unsupported for SMPTE
// timing or format 2, and OutOfRange when a limit is exceeded.
[[nodiscard]] av::core::Result<MidiFile> parse_smf(std::span<const std::uint8_t> bytes);

// Writes a Standard MIDI File. Events in each track must be in non-decreasing tick order and
// channel messages must be 2 or 3 bytes long. Returns InvalidArgument otherwise.
[[nodiscard]] av::core::Result<std::vector<std::uint8_t>> write_smf(const MidiFile& file);

} // namespace av::midi

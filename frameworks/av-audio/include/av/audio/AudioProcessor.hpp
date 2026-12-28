#pragma once

#include "av/audio/AudioBuffer.hpp"

#include <cstdint>

namespace av::audio {

// Transport state handed to the processor with every cycle.
struct TransportInfo {
    std::uint64_t position_frames = 0; // frames played (or recorded) since the last rewind
    bool playing = false;
};

// Code that produces or consumes audio on the real-time thread.
//
// Real-time rules (docs/engineering/real-time-rules.md) apply to every override:
//  - no heap allocation, no blocking locks, no file or console I/O, no logging;
//  - all buffers are preallocated before the engine starts.
class AudioProcessor {
public:
    AudioProcessor() = default;
    AudioProcessor(const AudioProcessor&) = delete;
    AudioProcessor& operator=(const AudioProcessor&) = delete;
    virtual ~AudioProcessor() = default;

    // Playback: `output` is filled and `input` is empty.
    // Capture: `output` is empty and `input` holds the recorded frames.
    virtual void process(AudioBufferView output, ConstAudioBufferView input,
                         const TransportInfo& transport) noexcept = 0;
};

} // namespace av::audio

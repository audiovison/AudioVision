#pragma once

#include "av/midi/MidiEvent.hpp"

#include <cstddef>
#include <cstdint>

namespace av::midi {

// MIDI clock generator: 24 pulses per quarter note (0xF8), plus start (0xFA) and stop (0xFC).
//
// Driven from the audio thread by advance(). Tick positions are tracked with fractional sample
// accuracy, so the average tick rate matches the tempo exactly over long runs.
// Not thread-safe: start(), stop() and set_bpm() must be called from the audio thread or while it
// is idle.
class MidiClockGenerator {
public:
    static constexpr std::uint32_t kPulsesPerQuarter = 24;

    MidiClockGenerator(double sample_rate, double bpm);

    // Invalid tempo (not finite, or not positive) is ignored.
    void set_bpm(double bpm) noexcept;
    [[nodiscard]] double bpm() const noexcept { return bpm_; }

    // Start sends 0xFA at the beginning of the next block, followed by clock ticks.
    void start() noexcept;
    // Stop sends 0xFC at the beginning of the next block and no more ticks follow.
    void stop() noexcept;
    [[nodiscard]] bool running() const noexcept { return running_; }

    // Advances the clock by `frames` samples and emits every message that falls inside the block.
    void advance(std::size_t frames, MidiEventSink& sink) noexcept;

    [[nodiscard]] std::uint64_t pulses_sent() const noexcept { return pulses_; }

private:
    double sample_rate_;
    double bpm_;
    double samples_per_pulse_ = 0.0;
    double next_pulse_ = 0.0; // offset of the next pulse from the start of the next block
    bool running_ = false;
    bool pending_start_ = false;
    bool pending_stop_ = false;
    std::uint64_t pulses_ = 0;

    void update_period() noexcept;
};

} // namespace av::midi

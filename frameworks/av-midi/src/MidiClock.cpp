#include "av/midi/MidiClock.hpp"

#include "av/midi/MidiMessage.hpp"

#include <cmath>

namespace av::midi {

MidiClockGenerator::MidiClockGenerator(double sample_rate, double bpm)
    : sample_rate_(sample_rate > 0.0 && std::isfinite(sample_rate) ? sample_rate : 48000.0),
      bpm_(120.0) {
    set_bpm(bpm);
}

void MidiClockGenerator::set_bpm(double bpm) noexcept {
    if (!std::isfinite(bpm) || bpm <= 0.0) {
        return;
    }
    bpm_ = bpm;
    update_period();
}

void MidiClockGenerator::update_period() noexcept {
    // 24 pulses per quarter note: pulses per minute = bpm * 24, so one pulse lasts 60 / (bpm * 24)
    // seconds.
    samples_per_pulse_ = sample_rate_ * 60.0 / (bpm_ * static_cast<double>(kPulsesPerQuarter));
}

void MidiClockGenerator::start() noexcept {
    running_ = true;
    pending_start_ = true;
    pending_stop_ = false;
    next_pulse_ = 0.0;
}

void MidiClockGenerator::stop() noexcept {
    if (running_) {
        pending_stop_ = true;
    }
    running_ = false;
}

void MidiClockGenerator::advance(std::size_t frames, MidiEventSink& sink) noexcept {
    if (pending_stop_) {
        sink.on_midi(0, realtime(kStopStatus));
        pending_stop_ = false;
    }
    if (!running_) {
        return;
    }
    if (pending_start_) {
        sink.on_midi(0, realtime(kStartStatus));
        pending_start_ = false;
    }

    const double block = static_cast<double>(frames);
    while (next_pulse_ < block) {
        const auto offset = static_cast<std::size_t>(next_pulse_);
        sink.on_midi(offset, realtime(kClockStatus));
        ++pulses_;
        next_pulse_ += samples_per_pulse_;
    }
    next_pulse_ -= block;
}

} // namespace av::midi

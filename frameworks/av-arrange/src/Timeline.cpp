#include "av/arrange/Timeline.hpp"

#include <cmath>

namespace av::arrange {

bool is_valid_tempo(double bpm) noexcept {
    return std::isfinite(bpm) && bpm >= 20.0 && bpm <= 400.0;
}

bool is_valid_time_signature(TimeSignature sig) noexcept {
    if (sig.numerator < 1 || sig.numerator > 32) {
        return false;
    }
    switch (sig.denominator) {
    case 1:
    case 2:
    case 4:
    case 8:
    case 16:
    case 32:
        return true;
    default:
        return false;
    }
}

std::uint64_t beats_to_frames(double beats, double bpm, std::uint32_t sample_rate) noexcept {
    if (!(beats > 0.0) || !is_valid_tempo(bpm) || sample_rate == 0) {
        return 0;
    }
    const double frames = beats * 60.0 * static_cast<double>(sample_rate) / bpm;
    return static_cast<std::uint64_t>(std::llround(frames));
}

double frames_to_beats(std::uint64_t frames, double bpm, std::uint32_t sample_rate) noexcept {
    if (!is_valid_tempo(bpm) || sample_rate == 0) {
        return 0.0;
    }
    return static_cast<double>(frames) * bpm / (60.0 * static_cast<double>(sample_rate));
}

BarPosition frames_to_bar_position(std::uint64_t frames, double bpm, std::uint32_t sample_rate,
                                   TimeSignature sig) noexcept {
    if (!is_valid_time_signature(sig)) {
        return {};
    }
    // Beat units are the denominator's notes: an eighth-note beat unit in 6/8 has
    // denominator 8, so one quarter note is two beat units.
    const double quarters = frames_to_beats(frames, bpm, sample_rate);
    const double units = quarters * static_cast<double>(sig.denominator) / 4.0;
    const double numerator = static_cast<double>(sig.numerator);
    const auto bar_index = static_cast<std::uint32_t>(std::floor(units / numerator));
    const auto beat_index = static_cast<std::uint32_t>(std::floor(std::fmod(units, numerator)));
    return BarPosition{bar_index + 1, beat_index + 1};
}

} // namespace av::arrange

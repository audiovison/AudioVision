#pragma once

#include <cstdint>

// Tempo and bar/beat helpers. Positions are in frames at a given sample rate.
// Beats are quarter notes; the time signature decides how beats group into bars.

namespace av::arrange {

struct TimeSignature {
    std::uint8_t numerator = 4;   // 1..32
    std::uint8_t denominator = 4; // 1, 2, 4, 8, 16 or 32
};

// 1-based bar and beat numbers.
struct BarPosition {
    std::uint32_t bar = 1;
    std::uint32_t beat = 1;
};

[[nodiscard]] bool is_valid_tempo(double bpm) noexcept; // 20..400 BPM, finite
[[nodiscard]] bool is_valid_time_signature(TimeSignature sig) noexcept;

[[nodiscard]] std::uint64_t beats_to_frames(double beats, double bpm,
                                            std::uint32_t sample_rate) noexcept;
[[nodiscard]] double frames_to_beats(std::uint64_t frames, double bpm,
                                     std::uint32_t sample_rate) noexcept;
[[nodiscard]] BarPosition frames_to_bar_position(std::uint64_t frames, double bpm,
                                                 std::uint32_t sample_rate,
                                                 TimeSignature sig) noexcept;

} // namespace av::arrange

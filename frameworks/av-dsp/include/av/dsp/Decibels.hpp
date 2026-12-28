#pragma once

#include <cmath>
#include <limits>

namespace av::dsp {

// Converts decibels to a linear gain factor. 0 dB is 1.0, -6 dB is about 0.501.
[[nodiscard]] inline float db_to_gain(float db) noexcept {
    return std::pow(10.0f, db / 20.0f);
}

// Converts a linear gain to decibels. Zero or negative input returns -infinity.
[[nodiscard]] inline float gain_to_db(float gain) noexcept {
    constexpr float kSmallest = std::numeric_limits<float>::min();
    // Clamp before the logarithm so the argument is always positive. Silence is handled explicitly.
    const float safe = gain > kSmallest ? gain : kSmallest;
    const float db = 20.0f * std::log10(safe);
    return gain > kSmallest ? db : -std::numeric_limits<float>::infinity();
}

} // namespace av::dsp

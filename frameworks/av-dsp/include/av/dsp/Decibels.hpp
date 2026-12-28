#pragma once

#include <algorithm>
#include <cmath>
#include <limits>

namespace av::dsp {

// Converts decibels to a linear gain factor. 0 dB is 1.0, -6 dB is about 0.501.
[[nodiscard]] inline float db_to_gain(float db) noexcept {
    return std::pow(10.0f, db / 20.0f);
}

// Converts a linear gain to decibels. Zero or negative input returns -infinity.
[[nodiscard]] inline float gain_to_db(float gain) noexcept {
    // The logarithm argument is clamped to the smallest positive subnormal, so it is always
    // positive. Zero, negative and NaN gains are silence; positive subnormal gains give a finite dB
    // value.
    constexpr float kFloor = std::numeric_limits<float>::denorm_min();
    const float safe = std::max(gain, kFloor);
    const float db = 20.0f * std::log10(safe);
    return gain >= kFloor ? db : -std::numeric_limits<float>::infinity();
}

} // namespace av::dsp

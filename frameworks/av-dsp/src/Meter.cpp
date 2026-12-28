#include "av/dsp/Meter.hpp"

#include <cmath>

namespace av::dsp {

LevelMeter::LevelMeter(float peak_decay) noexcept {
    if (peak_decay != peak_decay) { // NaN
        peak_decay_ = kDefaultPeakDecay;
    } else if (peak_decay < 0.0f) {
        peak_decay_ = 0.0f;
    } else if (peak_decay > 1.0f) {
        peak_decay_ = 1.0f;
    } else {
        peak_decay_ = peak_decay;
    }
}

void LevelMeter::process(const float* samples, std::size_t count) noexcept {
    if (samples == nullptr) {
        return;
    }
    for (std::size_t i = 0; i < count; ++i) {
        const float magnitude = std::fabs(samples[i]);
        // The held peak decays once per sample, then takes any new larger value.
        peak_ *= peak_decay_;
        if (magnitude > peak_) {
            peak_ = magnitude;
        }
        sum_squares_ += static_cast<double>(samples[i]) * static_cast<double>(samples[i]);
    }
    count_ += count;
}

float LevelMeter::rms() const noexcept {
    if (count_ == 0) {
        return 0.0f;
    }
    return static_cast<float>(std::sqrt(sum_squares_ / static_cast<double>(count_)));
}

void LevelMeter::reset() noexcept {
    peak_ = 0.0f;
    sum_squares_ = 0.0;
    count_ = 0;
}

} // namespace av::dsp

#pragma once

#include <cstddef>

namespace av::dsp {

// Peak and RMS level of a stream, with a peak that falls back down over time.
// Operates on interleaved or mono samples: pass the total sample count.
class LevelMeter {
public:
    // `peak_decay` is the per-sample multiplier applied to the held peak (for example 0.9999).
    explicit LevelMeter(float peak_decay = 0.9999f) noexcept;

    // Processes `count` samples and updates the peak and RMS readings.
    void process(const float* samples, std::size_t count) noexcept;

    // Peak of the most recent samples, decaying over time. Linear amplitude.
    [[nodiscard]] float peak() const noexcept { return peak_; }
    // RMS of everything since the last reset(), using a running sum of squares.
    [[nodiscard]] float rms() const noexcept;
    void reset() noexcept;

private:
    float peak_decay_;
    float peak_ = 0.0f;
    double sum_squares_ = 0.0;
    std::size_t count_ = 0;
};

} // namespace av::dsp

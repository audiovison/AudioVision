#pragma once

#include <cstddef>

namespace av::dsp {

// Peak and RMS level of a stream, with a peak that falls back down over time.
// Operates on interleaved or mono samples: pass the total sample count.
//
// Measurement windows:
//  - peak() is a held value that decays per sample. It is not a windowed maximum.
//  - rms() is cumulative since the last reset(). It is not a sliding window. For a fixed
//    window (for example one meter update), call reset() at the start of each window.
class LevelMeter {
public:
    static constexpr float kDefaultPeakDecay = 0.9999f;

    // `peak_decay` is the per-sample multiplier applied to the held peak, in [0, 1].
    // Values outside that range are clamped to it. NaN falls back to kDefaultPeakDecay.
    explicit LevelMeter(float peak_decay = kDefaultPeakDecay) noexcept;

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

#pragma once

namespace av::dsp {

// Second-order IIR filter (Direct Form I) with coefficients from the RBJ Audio EQ Cookbook.
// Each channel needs its own Biquad, because the filter keeps state between samples.
// process() does no allocation and no locking, so it is safe on the real-time thread.
class Biquad {
public:
    // Normalised coefficients (a0 == 1). Plain data, so a control thread can design them and hand
    // them to the audio thread without locks.
    struct Coefficients {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;

        friend bool operator==(const Coefficients&, const Coefficients&) = default;
    };

    // Largest gain accepted by peak and shelf designs, in dB.
    static constexpr double kMaxGainDb = 60.0;

    // All setters require 0 < frequency < sample_rate / 2 and q > 0. Gains must be within
    // +/-kMaxGainDb. Shelf slope must be in (0, 1]. Designs that would produce non-finite
    // coefficients are rejected. Invalid input leaves the filter unchanged.
    void set_lowpass(double sample_rate, double frequency, double q) noexcept;
    void set_highpass(double sample_rate, double frequency, double q) noexcept;
    void set_peak(double sample_rate, double frequency, double q, double gain_db) noexcept;
    // Shelves: `slope` is the RBJ shelf slope S (1.0 gives the steepest shelf without overshoot).
    // Frequency is the shelf midpoint. Invalid input leaves the filter unchanged.
    void set_low_shelf(double sample_rate, double frequency, double slope, double gain_db) noexcept;
    void set_high_shelf(double sample_rate, double frequency, double slope,
                        double gain_db) noexcept;
    void set_passthrough() noexcept;

    // Replaces the coefficients only. The delay state is kept. Non-finite or a0-zero values are
    // rejected and leave the filter unchanged.
    void set_coefficients(const Coefficients& c) noexcept;
    [[nodiscard]] const Coefficients& coefficients() const noexcept { return c_; }

    // Clears the delay state (for example at a transport rewind).
    void reset() noexcept;

    [[nodiscard]] float process(float input) noexcept;

private:
    void normalise_and_store(double b0, double b1, double b2, double a0, double a1,
                             double a2) noexcept;

    Coefficients c_{};
    // Delay state.
    double x1_ = 0.0, x2_ = 0.0, y1_ = 0.0, y2_ = 0.0;
};

} // namespace av::dsp

#include "av/dsp/Biquad.hpp"

#include <cmath>

namespace av::dsp {

namespace {

constexpr double kPi = 3.14159265358979323846;

bool valid_gain(double gain_db) noexcept {
    return std::isfinite(gain_db) && gain_db >= -Biquad::kMaxGainDb &&
           gain_db <= Biquad::kMaxGainDb;
}

bool valid(double sample_rate, double frequency, double q) noexcept {
    if (!std::isfinite(sample_rate) || !std::isfinite(frequency) || !std::isfinite(q)) {
        return false;
    }
    return sample_rate > 0.0 && frequency > 0.0 && frequency < sample_rate / 2.0 && q > 0.0;
}

} // namespace

void Biquad::set_lowpass(double sample_rate, double frequency, double q) noexcept {
    if (!valid(sample_rate, frequency, q)) {
        return;
    }
    const double w0 = 2.0 * kPi * frequency / sample_rate;
    const double cos_w0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double b1 = 1.0 - cos_w0;
    normalise_and_store(b1 / 2.0, b1, b1 / 2.0, 1.0 + alpha, -2.0 * cos_w0, 1.0 - alpha);
}

void Biquad::set_highpass(double sample_rate, double frequency, double q) noexcept {
    if (!valid(sample_rate, frequency, q)) {
        return;
    }
    const double w0 = 2.0 * kPi * frequency / sample_rate;
    const double cos_w0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double b1 = -(1.0 + cos_w0);
    normalise_and_store(-b1 / 2.0, b1, -b1 / 2.0, 1.0 + alpha, -2.0 * cos_w0, 1.0 - alpha);
}

void Biquad::set_peak(double sample_rate, double frequency, double q, double gain_db) noexcept {
    if (!valid(sample_rate, frequency, q) || !valid_gain(gain_db)) {
        return;
    }
    const double a = std::pow(10.0, gain_db / 40.0);
    const double w0 = 2.0 * kPi * frequency / sample_rate;
    const double cos_w0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    normalise_and_store(1.0 + alpha * a, -2.0 * cos_w0, 1.0 - alpha * a, 1.0 + alpha / a,
                        -2.0 * cos_w0, 1.0 - alpha / a);
}

namespace {

// Shared RBJ shelf coefficients. `high` selects the high shelf.
bool shelf_coefficients(double sample_rate, double frequency, double slope, double gain_db,
                        bool high, double out[6]) noexcept {
    if (!valid(sample_rate, frequency, slope) || slope > 1.0 || !valid_gain(gain_db)) {
        return false;
    }
    const double a = std::pow(10.0, gain_db / 40.0);
    const double w0 = 2.0 * kPi * frequency / sample_rate;
    const double cos_w0 = std::cos(w0);
    const double root = (a + 1.0 / a) * (1.0 / slope - 1.0) + 2.0;
    if (root < 0.0) {
        return false; // slope too steep for this gain
    }
    const double alpha = std::sin(w0) / 2.0 * std::sqrt(root);
    const double two_sqrt_a_alpha = 2.0 * std::sqrt(a) * alpha;
    if (!high) {
        out[0] = a * ((a + 1.0) - (a - 1.0) * cos_w0 + two_sqrt_a_alpha);
        out[1] = 2.0 * a * ((a - 1.0) - (a + 1.0) * cos_w0);
        out[2] = a * ((a + 1.0) - (a - 1.0) * cos_w0 - two_sqrt_a_alpha);
        out[3] = (a + 1.0) + (a - 1.0) * cos_w0 + two_sqrt_a_alpha;
        out[4] = -2.0 * ((a - 1.0) + (a + 1.0) * cos_w0);
        out[5] = (a + 1.0) + (a - 1.0) * cos_w0 - two_sqrt_a_alpha;
    } else {
        out[0] = a * ((a + 1.0) + (a - 1.0) * cos_w0 + two_sqrt_a_alpha);
        out[1] = -2.0 * a * ((a - 1.0) + (a + 1.0) * cos_w0);
        out[2] = a * ((a + 1.0) + (a - 1.0) * cos_w0 - two_sqrt_a_alpha);
        out[3] = (a + 1.0) - (a - 1.0) * cos_w0 + two_sqrt_a_alpha;
        out[4] = 2.0 * ((a - 1.0) - (a + 1.0) * cos_w0);
        out[5] = (a + 1.0) - (a - 1.0) * cos_w0 - two_sqrt_a_alpha;
    }
    return true;
}

} // namespace

void Biquad::set_low_shelf(double sample_rate, double frequency, double slope,
                           double gain_db) noexcept {
    double c[6];
    if (shelf_coefficients(sample_rate, frequency, slope, gain_db, false, c)) {
        normalise_and_store(c[0], c[1], c[2], c[3], c[4], c[5]);
    }
}

void Biquad::set_high_shelf(double sample_rate, double frequency, double slope,
                            double gain_db) noexcept {
    double c[6];
    if (shelf_coefficients(sample_rate, frequency, slope, gain_db, true, c)) {
        normalise_and_store(c[0], c[1], c[2], c[3], c[4], c[5]);
    }
}

void Biquad::set_passthrough() noexcept {
    c_ = Coefficients{};
}

void Biquad::set_coefficients(const Coefficients& c) noexcept {
    if (!std::isfinite(c.b0) || !std::isfinite(c.b1) || !std::isfinite(c.b2) ||
        !std::isfinite(c.a1) || !std::isfinite(c.a2)) {
        return;
    }
    c_ = c;
}

void Biquad::reset() noexcept {
    x1_ = x2_ = y1_ = y2_ = 0.0;
}

void Biquad::normalise_and_store(double b0, double b1, double b2, double a0, double a1,
                                 double a2) noexcept {
    if (!std::isfinite(a0) || a0 == 0.0) {
        return;
    }
    const Coefficients c{b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0};
    set_coefficients(c);
}

float Biquad::process(float input) noexcept {
    const double x = static_cast<double>(input);
    const double y = c_.b0 * x + c_.b1 * x1_ + c_.b2 * x2_ - c_.a1 * y1_ - c_.a2 * y2_;
    x2_ = x1_;
    x1_ = x;
    y2_ = y1_;
    y1_ = y;
    return static_cast<float>(y);
}

} // namespace av::dsp

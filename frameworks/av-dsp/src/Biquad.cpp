#include "av/dsp/Biquad.hpp"

#include <cmath>

namespace av::dsp {

namespace {

constexpr double kPi = 3.14159265358979323846;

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
    set_coefficients(b1 / 2.0, b1, b1 / 2.0, 1.0 + alpha, -2.0 * cos_w0, 1.0 - alpha);
}

void Biquad::set_highpass(double sample_rate, double frequency, double q) noexcept {
    if (!valid(sample_rate, frequency, q)) {
        return;
    }
    const double w0 = 2.0 * kPi * frequency / sample_rate;
    const double cos_w0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    const double b1 = -(1.0 + cos_w0);
    set_coefficients(-b1 / 2.0, b1, -b1 / 2.0, 1.0 + alpha, -2.0 * cos_w0, 1.0 - alpha);
}

void Biquad::set_peak(double sample_rate, double frequency, double q, double gain_db) noexcept {
    if (!valid(sample_rate, frequency, q) || !std::isfinite(gain_db)) {
        return;
    }
    const double a = std::pow(10.0, gain_db / 40.0);
    const double w0 = 2.0 * kPi * frequency / sample_rate;
    const double cos_w0 = std::cos(w0);
    const double alpha = std::sin(w0) / (2.0 * q);
    set_coefficients(1.0 + alpha * a, -2.0 * cos_w0, 1.0 - alpha * a, 1.0 + alpha / a,
                     -2.0 * cos_w0, 1.0 - alpha / a);
}

void Biquad::set_passthrough() noexcept {
    set_coefficients(1.0, 0.0, 0.0, 1.0, 0.0, 0.0);
}

void Biquad::reset() noexcept {
    x1_ = x2_ = y1_ = y2_ = 0.0;
}

void Biquad::set_coefficients(double b0, double b1, double b2, double a0, double a1,
                              double a2) noexcept {
    b0_ = b0 / a0;
    b1_ = b1 / a0;
    b2_ = b2 / a0;
    a1_ = a1 / a0;
    a2_ = a2 / a0;
}

float Biquad::process(float input) noexcept {
    const double x = static_cast<double>(input);
    const double y = b0_ * x + b1_ * x1_ + b2_ * x2_ - a1_ * y1_ - a2_ * y2_;
    x2_ = x1_;
    x1_ = x;
    y2_ = y1_;
    y1_ = y;
    return static_cast<float>(y);
}

} // namespace av::dsp

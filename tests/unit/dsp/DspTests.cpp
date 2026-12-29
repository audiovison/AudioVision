#include "MiniTest.hpp"
#include "av/dsp/Biquad.hpp"
#include "av/dsp/Decibels.hpp"
#include "av/dsp/DelayLine.hpp"
#include "av/dsp/Meter.hpp"
#include "av/dsp/SmoothedValue.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {

constexpr double kTwoPi = 6.283185307179586476925286766559;
constexpr double kRate = 48000.0;

// Steady-state amplitude of `filter` driven by a sine at `frequency`.
float steady_state_gain(av::dsp::Biquad& filter, double frequency) {
    filter.reset();
    const std::size_t total = 48000;
    float peak = 0.0f;
    for (std::size_t n = 0; n < total; ++n) {
        const float x =
            static_cast<float>(std::sin(kTwoPi * frequency * static_cast<double>(n) / kRate));
        const float y = filter.process(x);
        if (n > total / 2) { // skip the transient
            peak = std::fmax(peak, std::fabs(y));
        }
    }
    return peak;
}

} // namespace

AV_TEST("dB and linear gain convert both ways") {
    AV_CHECK(std::fabs(av::dsp::db_to_gain(0.0f) - 1.0f) < 1e-6f);
    AV_CHECK(std::fabs(av::dsp::db_to_gain(-6.0206f) - 0.5f) < 1e-4f);
    AV_CHECK(std::fabs(av::dsp::gain_to_db(av::dsp::db_to_gain(-12.0f)) + 12.0f) < 1e-4f);
    AV_CHECK(av::dsp::gain_to_db(0.0f) < -1000.0f);
}

AV_TEST("SmoothedValue reaches its target in exactly the ramp length") {
    av::dsp::SmoothedValue value(0.0f, 4);
    value.set_target(1.0f);
    AV_CHECK(!value.settled());
    float last = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const float next = value.next();
        AV_CHECK(next > last);
        last = next;
    }
    AV_CHECK(value.next() == 1.0f);
    AV_CHECK(value.settled());
    AV_CHECK(value.next() == 1.0f);
}

AV_TEST("SmoothedValue with zero ramp jumps immediately") {
    av::dsp::SmoothedValue value(0.0f, 0);
    value.set_target(0.75f);
    AV_CHECK(value.next() == 0.75f);
    AV_CHECK(value.settled());
}

AV_TEST("Biquad lowpass passes low frequencies and attenuates high ones") {
    av::dsp::Biquad filter;
    filter.set_lowpass(kRate, 1000.0, 0.707);
    const float low = steady_state_gain(filter, 100.0);
    const float high = steady_state_gain(filter, 10000.0);
    AV_CHECK(low > 0.98f && low < 1.02f);
    AV_CHECK(high < 0.05f);
}

AV_TEST("Biquad highpass blocks DC and passes high frequencies") {
    av::dsp::Biquad filter;
    filter.set_highpass(kRate, 1000.0, 0.707);
    AV_CHECK(steady_state_gain(filter, 20.0) < 0.05f);
    const float high = steady_state_gain(filter, 10000.0);
    AV_CHECK(high > 0.98f && high < 1.02f);
}

AV_TEST("Biquad peak filter boosts by the requested gain at its centre frequency") {
    av::dsp::Biquad filter;
    filter.set_peak(kRate, 1000.0, 1.0, 6.0);
    const float boost = steady_state_gain(filter, 1000.0);
    AV_CHECK(std::fabs(av::dsp::gain_to_db(boost) - 6.0f) < 0.3f);
}

AV_TEST("Biquad passthrough and zero-gain peak leave the signal unchanged") {
    av::dsp::Biquad passthrough;
    passthrough.set_passthrough();
    AV_CHECK(passthrough.process(0.3f) == 0.3f);

    av::dsp::Biquad flat;
    flat.set_peak(kRate, 1000.0, 1.0, 0.0);
    const float gain = steady_state_gain(flat, 1000.0);
    AV_CHECK(std::fabs(gain - 1.0f) < 0.01f);
}

AV_TEST("Biquad ignores invalid parameters and keeps its previous setting") {
    av::dsp::Biquad filter;
    filter.set_passthrough();
    filter.set_lowpass(kRate, 30000.0, 0.707); // above Nyquist: rejected
    filter.set_lowpass(kRate, 1000.0, 0.0);    // q must be positive: rejected
    AV_CHECK(filter.process(0.5f) == 0.5f);
}

AV_TEST("DelayLine returns the sample pushed the requested number of steps ago") {
    av::dsp::DelayLine line(8);
    for (int i = 1; i <= 10; ++i) {
        line.push(static_cast<float>(i));
    }
    AV_CHECK(line.read(0) == 10.0f);
    AV_CHECK(line.read(1) == 9.0f);
    AV_CHECK(line.read(8) == 2.0f);
    AV_CHECK(line.read(100) == 2.0f); // clamped to max_delay
}

AV_TEST("DelayLine starts silent and reset clears it") {
    av::dsp::DelayLine line(4);
    AV_CHECK(line.read(2) == 0.0f);
    line.push(0.9f);
    line.reset();
    AV_CHECK(line.read(0) == 0.0f);
    AV_CHECK(line.max_delay() == 4);
}

AV_TEST("LevelMeter reports peak and RMS of a known signal") {
    // A full-scale square wave of amplitude 0.5 has RMS 0.5 and peak 0.5.
    std::vector<float> square(1000);
    for (std::size_t i = 0; i < square.size(); ++i) {
        square[i] = (i / 10) % 2 == 0 ? 0.5f : -0.5f;
    }
    av::dsp::LevelMeter meter(1.0f); // no decay, so the peak holds
    meter.process(square.data(), square.size());
    AV_CHECK(std::fabs(meter.peak() - 0.5f) < 1e-6f);
    AV_CHECK(std::fabs(meter.rms() - 0.5f) < 1e-4f);

    meter.reset();
    AV_CHECK(meter.peak() == 0.0f);
    AV_CHECK(meter.rms() == 0.0f);
}

AV_TEST("LevelMeter peak decays when the signal drops") {
    av::dsp::LevelMeter meter(0.9f);
    const float loud = 1.0f;
    meter.process(&loud, 1);
    AV_CHECK(meter.peak() == 1.0f);
    const std::vector<float> quiet(10, 0.0f);
    meter.process(quiet.data(), quiet.size());
    AV_CHECK(meter.peak() < 0.5f);
    AV_CHECK(meter.peak() > 0.0f);
}

AV_TEST("Positive subnormal gain converts to a finite dB value") {
    const float tiny = std::numeric_limits<float>::denorm_min();
    const float db = av::dsp::gain_to_db(tiny);
    AV_CHECK(std::isfinite(db));
    AV_CHECK(db < -800.0f && db > -1000.0f);
    AV_CHECK(av::dsp::gain_to_db(std::numeric_limits<float>::quiet_NaN()) < -1000.0f);
    AV_CHECK(av::dsp::gain_to_db(-1.0f) < -1000.0f);
}

AV_TEST("DelayLine rejects a maximum delay that cannot be stored") {
    bool threw_max = false;
    try {
        av::dsp::DelayLine line(std::numeric_limits<std::size_t>::max());
    } catch (const std::length_error&) {
        threw_max = true;
    }
    AV_CHECK(threw_max);

    bool threw_edge = false;
    try {
        av::dsp::DelayLine line(std::numeric_limits<std::size_t>::max() - 1);
    } catch (const std::length_error&) {
        threw_edge = true;
    }
    AV_CHECK(threw_edge);
}

AV_TEST("LevelMeter clamps the peak decay to [0, 1] and maps NaN to the default") {
    const float loud = 1.0f;
    const float quiet = 0.0f;

    av::dsp::LevelMeter negative(-1.0f); // clamped to 0: the peak is gone after one quiet sample
    negative.process(&loud, 1);
    negative.process(&quiet, 1);
    AV_CHECK(negative.peak() == 0.0f);

    av::dsp::LevelMeter above(2.0f); // clamped to 1: the peak holds
    above.process(&loud, 1);
    above.process(&quiet, 1);
    AV_CHECK(above.peak() == 1.0f);

    av::dsp::LevelMeter nan(std::numeric_limits<float>::quiet_NaN());
    nan.process(&loud, 1);
    nan.process(&quiet, 1);
    AV_CHECK(std::fabs(nan.peak() - av::dsp::LevelMeter::kDefaultPeakDecay) < 1e-6f);
}

AV_TEST("LevelMeter RMS is cumulative since reset, so reset defines the window") {
    av::dsp::LevelMeter meter(1.0f);
    const std::vector<float> loud(100, 0.5f);
    meter.process(loud.data(), loud.size());
    AV_CHECK(std::fabs(meter.rms() - 0.5f) < 1e-6f);

    // Without a reset, a quieter block only moves the average part of the way.
    const std::vector<float> quiet(100, 0.25f);
    meter.process(quiet.data(), quiet.size());
    AV_CHECK(std::fabs(meter.rms() - std::sqrt((0.25 * 100 + 0.0625 * 100) / 200.0)) < 1e-4f);

    // After a reset the window starts over and only the new block counts.
    meter.reset();
    meter.process(quiet.data(), quiet.size());
    AV_CHECK(std::fabs(meter.rms() - 0.25f) < 1e-6f);
}

AV_TEST("Biquad ignores non-finite parameters and keeps its previous setting") {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();

    av::dsp::Biquad filter;
    filter.set_passthrough();
    filter.set_peak(kRate, 1000.0, 1.0, nan);
    filter.set_peak(kRate, 1000.0, 1.0, inf);
    filter.set_lowpass(kRate, nan, 0.707);
    filter.set_highpass(kRate, 1000.0, inf);
    AV_CHECK(filter.process(0.5f) == 0.5f);
}

AV_TEST("Biquad rejects shelf slope above 1 and gains beyond 60 dB, leaving the filter unchanged") {
    av::dsp::Biquad b;
    b.set_lowpass(48000.0, 1000.0, 0.707);
    const auto before = b.coefficients();
    b.set_low_shelf(48000.0, 200.0, 1.5, 6.0); // slope > 1
    AV_CHECK(b.coefficients() == before);
    b.set_high_shelf(48000.0, 4000.0, 0.0, 6.0); // slope must be > 0
    AV_CHECK(b.coefficients() == before);
    b.set_peak(48000.0, 1000.0, 1.0, 100.0); // gain beyond 60 dB
    AV_CHECK(b.coefficients() == before);
    b.set_high_shelf(48000.0, 4000.0, 1.0, std::numeric_limits<double>::quiet_NaN());
    AV_CHECK(b.coefficients() == before);
    b.set_peak(48000.0, 24000.0, 1.0, 6.0); // at Nyquist: rejected
    AV_CHECK(b.coefficients() == before);
}

AV_TEST("Biquad accepts extreme valid designs with finite coefficients") {
    av::dsp::Biquad b;
    b.set_peak(44100.0, 20.0, 18.0, -60.0);
    auto c = b.coefficients();
    AV_CHECK(std::isfinite(c.b0) && std::isfinite(c.b1) && std::isfinite(c.b2));
    AV_CHECK(std::isfinite(c.a1) && std::isfinite(c.a2));
    b.set_low_shelf(44100.0, 20.0, 1.0, 60.0);
    c = b.coefficients();
    AV_CHECK(std::isfinite(c.b0) && std::isfinite(c.a2));
    b.set_high_shelf(48000.0, 22000.0, 0.1, -60.0);
    AV_CHECK(std::isfinite(b.process(1.0f)));
}

AV_TEST("Biquad set_coefficients rejects non-finite values and keeps the old ones") {
    av::dsp::Biquad b;
    b.set_lowpass(48000.0, 1000.0, 0.707);
    const auto good = b.coefficients();
    av::dsp::Biquad::Coefficients bad = good;
    bad.a1 = std::numeric_limits<double>::infinity();
    b.set_coefficients(bad);
    AV_CHECK(b.coefficients() == good);

    av::dsp::Biquad::Coefficients pass;
    b.set_coefficients(pass);
    AV_CHECK(b.process(0.5f) == 0.5f);
}

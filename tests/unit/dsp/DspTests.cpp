#include "MiniTest.hpp"
#include "av/dsp/Biquad.hpp"
#include "av/dsp/Decibels.hpp"
#include "av/dsp/DelayLine.hpp"
#include "av/dsp/Meter.hpp"
#include "av/dsp/SmoothedValue.hpp"

#include <cmath>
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

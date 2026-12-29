#include "MiniTest.hpp"
#include "av/fx/Effects.hpp"
#include "av/mixer/Mixer.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace av::fx;
using av::audio::AudioBufferView;
using av::audio::TransportInfo;
using av::core::ErrorCode;

namespace {

constexpr std::uint32_t kRate = 48000;
constexpr double kPi = 3.14159265358979323846;

// Interleaved stereo buffer, both channels equal to `mono`.
std::vector<float> stereo_of(const std::vector<float>& mono) {
    std::vector<float> out(mono.size() * 2);
    for (std::size_t f = 0; f < mono.size(); ++f) {
        out[2 * f] = mono[f];
        out[2 * f + 1] = mono[f];
    }
    return out;
}

std::vector<float> sine(double frequency, std::size_t frames, float amplitude = 0.5f) {
    std::vector<float> out(frames);
    for (std::size_t f = 0; f < frames; ++f) {
        out[f] = amplitude * static_cast<float>(
                                 std::sin(2.0 * kPi * frequency * static_cast<double>(f) / kRate));
    }
    return out;
}

// RMS of the left channel over frames [from, to).
double rms_left(const std::vector<float>& stereo, std::size_t from, std::size_t to) {
    double sum = 0.0;
    for (std::size_t f = from; f < to; ++f) {
        sum += static_cast<double>(stereo[2 * f]) * stereo[2 * f];
    }
    return std::sqrt(sum / static_cast<double>(to - from));
}

void run(av::mixer::Insert& effect, std::vector<float>& stereo) {
    const std::size_t frames = stereo.size() / 2;
    effect.process(AudioBufferView{stereo.data(), 2, frames}, TransportInfo{});
}

} // namespace

AV_TEST("GainEffect applies dB gain with a -60 dB floor and validates input") {
    GainEffect gain(kRate);
    AV_CHECK(gain.set_gain_db(-6.0f).ok());
    std::vector<float> stereo = stereo_of(std::vector<float>(4800, 1.0f));
    run(gain, stereo);
    AV_CHECK(std::fabs(stereo[2 * 4799] - 0.501187f) < 1e-3f); // -6 dB, after the 10 ms ramp

    AV_CHECK(gain.set_gain_db(-60.0f).ok());
    stereo = stereo_of(std::vector<float>(4800, 1.0f));
    run(gain, stereo);
    AV_CHECK(stereo[2 * 4799] == 0.0f);

    AV_CHECK(gain.set_gain_db(0.0f).ok());
    stereo = stereo_of(std::vector<float>(4800, 1.0f));
    run(gain, stereo);
    AV_CHECK(std::fabs(stereo[2 * 4799] - 1.0f) < 1e-5f);

    AV_CHECK(gain.set_gain_db(12.5f).error().code == ErrorCode::OutOfRange);
    AV_CHECK(!gain.set_gain_db(std::nanf("")).ok());
}

AV_TEST("GainEffect ramps gain changes instead of stepping") {
    GainEffect gain(kRate);
    AV_CHECK(gain.set_gain_db(-60.0f).ok());
    std::vector<float> warm = stereo_of(std::vector<float>(2400, 1.0f));
    run(gain, warm);
    AV_CHECK(gain.set_gain_db(0.0f).ok());
    std::vector<float> stereo = stereo_of(std::vector<float>(960, 1.0f));
    run(gain, stereo);
    AV_CHECK(stereo[0] < 0.01f);       // starts near the old silence
    AV_CHECK(stereo[2 * 959] > 0.99f); // ends at unity
    AV_CHECK(stereo[2 * 100] < stereo[2 * 400]);
}

AV_TEST("A peak EQ band boosts its centre frequency by the band gain") {
    EqEffect eq(kRate);
    AV_CHECK(eq.set_band(0, BandSettings{BandType::Peak, 1000.0f, 1.0f, 12.0f}).ok());
    const std::vector<float> input = sine(1000.0, 9600);
    std::vector<float> stereo = stereo_of(input);
    run(eq, stereo);
    const double ratio = rms_left(stereo, 4800, 9600) / rms_left(stereo_of(input), 4800, 9600);
    AV_CHECK(std::fabs(ratio - std::pow(10.0, 12.0 / 20.0)) < 0.08); // +12 dB is about 3.98x
}

AV_TEST("An EQ band set to Off passes the signal unchanged") {
    EqEffect eq(kRate);
    AV_CHECK(eq.set_band(0, BandSettings{BandType::Peak, 1000.0f, 1.0f, 12.0f}).ok());
    AV_CHECK(eq.set_band(0, BandSettings{BandType::Off, 1000.0f, 1.0f, 12.0f}).ok());
    const std::vector<float> input = sine(1000.0, 2000);
    std::vector<float> stereo = stereo_of(input);
    run(eq, stereo);
    for (std::size_t f = 0; f < input.size(); ++f) {
        AV_CHECK(stereo[2 * f] == input[f]);
    }
}

AV_TEST("EQ shelves: low shelf sets DC gain, high shelf leaves DC alone") {
    // RBJ shelves reach the full gain at DC (low) or Nyquist (high).
    EqEffect low(kRate);
    AV_CHECK(low.set_band(0, BandSettings{BandType::LowShelf, 200.0f, 1.0f, 6.0f}).ok());
    std::vector<float> dc = stereo_of(std::vector<float>(20000, 0.1f));
    run(low, dc);
    AV_CHECK(std::fabs(dc[2 * 19999] - 0.1f * std::pow(10.0f, 6.0f / 20.0f)) < 0.002f);

    EqEffect high(kRate);
    AV_CHECK(high.set_band(0, BandSettings{BandType::HighShelf, 4000.0f, 1.0f, 6.0f}).ok());
    std::vector<float> dc2 = stereo_of(std::vector<float>(20000, 0.1f));
    run(high, dc2);
    AV_CHECK(std::fabs(dc2[2 * 19999] - 0.1f) < 0.002f);

    // At Nyquist (alternating signal) the high shelf gives the full +6 dB.
    std::vector<float> nyquist(20000);
    for (std::size_t f = 0; f < nyquist.size(); ++f) {
        nyquist[f] = (f % 2 == 0) ? 0.1f : -0.1f;
    }
    std::vector<float> stereo = stereo_of(nyquist);
    EqEffect high2(kRate);
    AV_CHECK(high2.set_band(0, BandSettings{BandType::HighShelf, 4000.0f, 1.0f, 6.0f}).ok());
    run(high2, stereo);
    const double amplitude = std::fabs(stereo[2 * 19999]);
    AV_CHECK(std::fabs(amplitude - 0.1 * std::pow(10.0, 6.0 / 20.0)) < 0.003);
}

AV_TEST("EQ band validation") {
    EqEffect eq(kRate);
    AV_CHECK(!eq.set_band(kEqBands, BandSettings{}).ok());
    AV_CHECK(!eq.set_band(0, BandSettings{BandType::Peak, 10.0f, 1.0f, 0.0f}).ok()); // below 20 Hz
    AV_CHECK(
        !eq.set_band(0, BandSettings{BandType::Peak, 30000.0f, 1.0f, 0.0f}).ok()); // above 45 %
    AV_CHECK(
        !eq.set_band(0, BandSettings{BandType::Peak, 1000.0f, 0.0f, 0.0f}).ok()); // Q too small
    AV_CHECK(
        !eq.set_band(0, BandSettings{BandType::Peak, 1000.0f, 1.0f, 30.0f}).ok()); // gain too large
    AV_CHECK(eq.set_band(1, BandSettings{BandType::HighShelf, 8000.0f, 0.5f, -3.0f}).ok());
    AV_CHECK(eq.band(1).type == BandType::HighShelf);
    AV_CHECK(eq.band(1).gain_db == -3.0f);
}

AV_TEST("Lowpass passes DC and attenuates high frequencies; highpass does the reverse") {
    FilterEffect lp(kRate);
    AV_CHECK(lp.set_type(FilterType::Lowpass).ok());
    AV_CHECK(lp.set_cutoff(1000.0f).ok());
    std::vector<float> dc = stereo_of(std::vector<float>(9600, 1.0f));
    run(lp, dc);
    AV_CHECK(std::fabs(dc[2 * 9599] - 1.0f) < 1e-3f);

    FilterEffect lp2(kRate);
    AV_CHECK(lp2.set_type(FilterType::Lowpass).ok());
    AV_CHECK(lp2.set_cutoff(1000.0f).ok());
    const std::vector<float> high = sine(10000.0, 9600);
    std::vector<float> stereo = stereo_of(high);
    run(lp2, stereo);
    AV_CHECK(rms_left(stereo, 4800, 9600) / rms_left(stereo_of(high), 4800, 9600) < 0.02);

    FilterEffect hp(kRate);
    AV_CHECK(hp.set_type(FilterType::Highpass).ok());
    AV_CHECK(hp.set_cutoff(1000.0f).ok());
    std::vector<float> dc2 = stereo_of(std::vector<float>(9600, 1.0f));
    run(hp, dc2);
    AV_CHECK(std::fabs(dc2[2 * 9599]) < 1e-3f);
}

AV_TEST("FilterEffect validation") {
    FilterEffect f(kRate);
    AV_CHECK(!f.set_cutoff(5.0f).ok());
    AV_CHECK(!f.set_cutoff(40000.0f).ok());
    AV_CHECK(!f.set_resonance(0.0f).ok());
    AV_CHECK(f.set_resonance(0.707f).ok());
}

AV_TEST("Delay: an impulse comes back after exactly the delay time") {
    DelayEffect delay(kRate, 100.0f);
    AV_CHECK(delay.set_time_ms(10.0f).ok()); // 480 frames at 48 kHz
    AV_CHECK(delay.set_feedback(0.0f).ok());
    AV_CHECK(delay.set_mix(1.0f).ok());
    std::vector<float> impulse(1000, 0.0f);
    impulse[0] = 1.0f;
    std::vector<float> stereo = stereo_of(impulse);
    run(delay, stereo);
    AV_CHECK(stereo[0] == 0.0f); // mix 1: no dry signal
    AV_CHECK(stereo[2 * 479] == 0.0f);
    AV_CHECK(std::fabs(stereo[2 * 480] - 1.0f) < 1e-6f);
    AV_CHECK(stereo[2 * 481] == 0.0f);
}

AV_TEST("Delay feedback repeats the echo; dry mix passes the input") {
    DelayEffect delay(kRate, 100.0f);
    AV_CHECK(delay.set_time_ms(10.0f).ok());
    AV_CHECK(delay.set_feedback(0.5f).ok());
    AV_CHECK(delay.set_mix(1.0f).ok());
    std::vector<float> impulse(1600, 0.0f);
    impulse[0] = 1.0f;
    std::vector<float> stereo = stereo_of(impulse);
    run(delay, stereo);
    AV_CHECK(std::fabs(stereo[2 * 480] - 1.0f) < 1e-6f);
    AV_CHECK(std::fabs(stereo[2 * 960] - 0.5f) < 1e-6f);
    AV_CHECK(std::fabs(stereo[2 * 1440] - 0.25f) < 1e-6f);

    DelayEffect dry(kRate, 100.0f);
    AV_CHECK(dry.set_mix(0.0f).ok());
    const std::vector<float> input = sine(440.0, 1000);
    std::vector<float> out = stereo_of(input);
    run(dry, out);
    for (std::size_t f = 0; f < input.size(); ++f) {
        AV_CHECK(out[2 * f] == input[f]);
    }
}

AV_TEST("Delay parameter validation") {
    DelayEffect delay(kRate, 100.0f);
    AV_CHECK(!delay.set_time_ms(-1.0f).ok());
    AV_CHECK(!delay.set_time_ms(500.0f).ok()); // larger than the 100 ms buffer
    AV_CHECK(!delay.set_feedback(1.0f).ok());  // would never decay
    AV_CHECK(!delay.set_mix(1.5f).ok());
    AV_CHECK(delay.set_time_ms(100.0f).ok());
}

AV_TEST("Effects work as mixer inserts") {
    auto created = av::mixer::Mixer::create(kRate, 1, 0, 512);
    AV_CHECK(created.ok());
    auto mixer = std::move(created).value();
    GainEffect gain(kRate);
    AV_CHECK(gain.set_gain_db(-6.0f).ok());
    AV_CHECK(mixer->set_strip_insert(0, 0, &gain).ok());
    AV_CHECK(
        mixer->set_strip_pan(0, -1.0f).ok()); // hard left, so the left channel is the strip output

    std::vector<float> tone(512, 1.0f);
    std::vector<float> out(1024, 0.0f);
    const av::audio::ConstAudioBufferView input{tone.data(), 1, 512};
    TransportInfo transport;
    transport.playing = true;
    for (int block = 0; block < 4; ++block) {
        mixer->process(AudioBufferView{out.data(), 2, 512},
                       std::span<const av::audio::ConstAudioBufferView>(&input, 1), transport);
    }
    AV_CHECK(std::fabs(out[2 * 511] - 0.501187f) < 1e-3f);
}

namespace {

template <class F> bool throws_invalid_argument(F&& f) {
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

bool all_finite(const std::vector<float>& v) {
    for (float x : v) {
        if (!std::isfinite(x)) {
            return false;
        }
    }
    return true;
}

} // namespace

AV_TEST("DelayEffect rejects invalid sample rates and maximum delays by throwing") {
    AV_CHECK(throws_invalid_argument([] { DelayEffect d(0, 100.0f); }));
    AV_CHECK(throws_invalid_argument([] { DelayEffect d(7999, 100.0f); }));
    AV_CHECK(throws_invalid_argument([] { DelayEffect d(384001, 100.0f); }));
    AV_CHECK(throws_invalid_argument([] { DelayEffect d(48000, std::nanf("")); }));
    AV_CHECK(throws_invalid_argument(
        [] { DelayEffect d(48000, std::numeric_limits<float>::infinity()); }));
    AV_CHECK(throws_invalid_argument([] { DelayEffect d(48000, 0.0f); }));
    AV_CHECK(throws_invalid_argument([] { DelayEffect d(48000, 2000.5f); }));
    AV_CHECK(!throws_invalid_argument([] { DelayEffect d(8000, 1.0f); }));
    AV_CHECK(!throws_invalid_argument([] { DelayEffect d(384000, 2000.0f); }));
}

AV_TEST("DelayEffect maximum time is exact at 44.1 kHz and 48 kHz") {
    DelayEffect d441(44100, 10.0f);
    AV_CHECK(d441.max_time_ms() <= 10.0f && d441.max_time_ms() > 9.99f);
    AV_CHECK(d441.set_time_ms(d441.max_time_ms()).ok());
    AV_CHECK(!d441.set_time_ms(d441.max_time_ms() + 0.5f).ok());

    DelayEffect d48(48000, 100.0f);
    AV_CHECK(d48.max_time_ms() == 100.0f);
    AV_CHECK(d48.set_time_ms(100.0f).ok());
    AV_CHECK(!d48.set_time_ms(100.01f).ok());

    // 10 ms at 44.1 kHz is exactly 441 frames.
    DelayEffect echo(44100, 20.0f);
    AV_CHECK(echo.set_time_ms(10.0f).ok());
    AV_CHECK(echo.set_feedback(0.0f).ok());
    AV_CHECK(echo.set_mix(1.0f).ok());
    std::vector<float> impulse(1000, 0.0f);
    impulse[0] = 1.0f;
    std::vector<float> stereo = stereo_of(impulse);
    run(echo, stereo);
    AV_CHECK(std::fabs(stereo[2 * 441] - 1.0f) < 1e-6f);
    AV_CHECK(stereo[2 * 440] == 0.0f);
}

AV_TEST("Stereo effects do not leak signal between channels") {
    std::vector<float> left_only(4800 * 2, 0.0f);
    for (std::size_t f = 0; f < 4800; ++f) {
        left_only[2 * f] = 0.4f * std::sin(0.05f * static_cast<float>(f));
    }
    EqEffect eq(kRate);
    AV_CHECK(eq.set_band(0, BandSettings{BandType::Peak, 500.0f, 2.0f, 9.0f}).ok());
    eq.process(AudioBufferView{left_only.data(), 2, 4800}, TransportInfo{});
    FilterEffect lp(kRate);
    AV_CHECK(lp.set_cutoff(800.0f).ok());
    lp.process(AudioBufferView{left_only.data(), 2, 4800}, TransportInfo{});
    DelayEffect delay(kRate, 50.0f);
    AV_CHECK(delay.set_feedback(0.5f).ok());
    AV_CHECK(delay.set_mix(0.5f).ok());
    delay.process(AudioBufferView{left_only.data(), 2, 4800}, TransportInfo{});
    for (std::size_t f = 0; f < 4800; ++f) {
        AV_CHECK(left_only[2 * f + 1] == 0.0f);
    }
}

AV_TEST("Effects pass unsupported layouts through unchanged and accept empty buffers") {
    std::vector<float> mono(256);
    for (std::size_t i = 0; i < mono.size(); ++i) {
        mono[i] = 0.3f * static_cast<float>(i % 7) - 0.9f;
    }
    const std::vector<float> original = mono;

    GainEffect gain(kRate);
    AV_CHECK(gain.set_gain_db(-20.0f).ok());
    EqEffect eq(kRate);
    AV_CHECK(eq.set_band(0, BandSettings{BandType::Peak, 1000.0f, 1.0f, 12.0f}).ok());
    FilterEffect filter(kRate);
    AV_CHECK(filter.set_cutoff(300.0f).ok());
    DelayEffect delay(kRate, 10.0f);
    AV_CHECK(delay.set_mix(1.0f).ok());
    AV_CHECK(delay.set_time_ms(1.0f).ok());

    av::mixer::Insert* effects[] = {&gain, &eq, &filter, &delay};
    for (av::mixer::Insert* e : effects) {
        std::vector<float> buffer = mono;
        e->process(AudioBufferView{buffer.data(), 1, 256}, TransportInfo{});
        AV_CHECK(buffer == original);
        std::vector<float> six(256 * 6, 0.5f);
        e->process(AudioBufferView{six.data(), 6, 256}, TransportInfo{});
        for (float x : six) {
            AV_CHECK(x == 0.5f);
        }
        e->process(AudioBufferView{nullptr, 2, 0}, TransportInfo{});
        float dummy = 0.25f;
        e->process(AudioBufferView{&dummy, 2, 0}, TransportInfo{});
        AV_CHECK(dummy == 0.25f);
    }
}

AV_TEST("EQ changes every band at once and settles to passthrough exactly") {
    EqEffect eq(kRate);
    for (std::size_t b = 0; b < kEqBands; ++b) {
        AV_CHECK(eq.set_band(b, BandSettings{BandType::Peak,
                                             100.0f * static_cast<float>(b + 1) * 5.0f, 1.0f, 6.0f})
                     .ok());
    }
    std::vector<float> stereo = stereo_of(sine(1000.0, 4800));
    run(eq, stereo);
    AV_CHECK(all_finite(stereo));

    for (std::size_t b = 0; b < kEqBands; ++b) {
        AV_CHECK(eq.set_band(b, BandSettings{BandType::Off}).ok());
    }
    const std::vector<float> input = sine(1000.0, 4800);
    std::vector<float> out = stereo_of(input);
    run(eq, out);
    AV_CHECK(all_finite(out));
    // After the 10 ms crossfade the bands are passthrough, so the output equals the input exactly.
    for (std::size_t f = 1000; f < input.size(); ++f) {
        AV_CHECK(out[2 * f] == input[f]);
    }
}

AV_TEST("Filter cutoff and Q changes during playback stay finite and continuous") {
    FilterEffect lp(kRate);
    AV_CHECK(lp.set_cutoff(8000.0f).ok());
    const std::vector<float> input = sine(440.0, 48000, 0.5f);
    std::vector<float> out;
    out.reserve(input.size());
    for (std::size_t block = 0; block < input.size() / 256; ++block) {
        AV_CHECK(lp.set_cutoff(block % 2 == 0 ? 400.0f : 8000.0f).ok());
        AV_CHECK(lp.set_resonance(block % 3 == 0 ? 0.1f : 0.707f).ok());
        std::vector<float> stereo = stereo_of(
            std::vector<float>(input.begin() + static_cast<std::ptrdiff_t>(block * 256),
                               input.begin() + static_cast<std::ptrdiff_t>(block * 256 + 256)));
        run(lp, stereo);
        for (std::size_t f = 0; f < 256; ++f) {
            out.push_back(stereo[2 * f]);
        }
    }
    AV_CHECK(all_finite(out));
    float largest_step = 0.0f;
    for (std::size_t i = 1; i < out.size(); ++i) {
        largest_step = std::max(largest_step, std::fabs(out[i] - out[i - 1]));
    }
    // The input moves by at most 0.5 * 2*pi*440/48000 ~ 0.029 per sample, and with Q 0.1..0.707
    // the filter never peaks above unity. A cutoff or Q change every 256 frames (faster than the
    // 10 ms crossfade) must not produce a step larger than the signal itself allows.
    AV_CHECK(largest_step < 0.05f);
}

AV_TEST("Reset from another thread clears delay and filter state on the next block") {
    DelayEffect delay(kRate, 50.0f);
    AV_CHECK(delay.set_time_ms(5.0f).ok());
    AV_CHECK(delay.set_feedback(0.8f).ok());
    AV_CHECK(delay.set_mix(1.0f).ok());
    std::vector<float> impulse(1000, 0.0f);
    impulse[0] = 1.0f;
    std::vector<float> stereo = stereo_of(impulse);
    run(delay, stereo);
    std::vector<float> tail = stereo_of(std::vector<float>(1000, 0.0f));
    run(delay, tail);
    AV_CHECK(std::fabs(tail[2 * 200]) > 0.0f); // the echo is still ringing before the reset
    delay.reset();
    std::vector<float> after = stereo_of(std::vector<float>(1000, 0.0f));
    run(delay, after);
    for (float x : after) {
        AV_CHECK(x == 0.0f);
    }

    FilterEffect lp(kRate);
    AV_CHECK(lp.set_cutoff(500.0f).ok());
    std::vector<float> burst = stereo_of(sine(100.0, 256, 0.9f));
    run(lp, burst);
    lp.reset();
    std::vector<float> silence = stereo_of(std::vector<float>(256, 0.0f));
    run(lp, silence);
    for (float x : silence) {
        AV_CHECK(x == 0.0f);
    }
}

AV_TEST("Parameter extremes process to finite output at 44.1 kHz and 48 kHz") {
    for (std::uint32_t rate : {44100u, 48000u}) {
        EqEffect eq(rate);
        AV_CHECK(eq.set_band(0, BandSettings{BandType::Peak, 20.0f, 18.0f, 24.0f}).ok());
        AV_CHECK(eq.set_band(1, BandSettings{BandType::Peak, 0.4f * static_cast<float>(rate), 0.1f,
                                             -24.0f})
                     .ok());
        AV_CHECK(eq.set_band(2, BandSettings{BandType::LowShelf, 20.0f, 0.1f, -24.0f}).ok());
        AV_CHECK(eq.set_band(3, BandSettings{BandType::HighShelf, 0.4f * static_cast<float>(rate),
                                             1.0f, 24.0f})
                     .ok());
        AV_CHECK(!eq.set_band(3, BandSettings{BandType::HighShelf, 0.4f * static_cast<float>(rate),
                                              1.5f, 24.0f})
                      .ok());
        AV_CHECK(!eq.set_band(0, BandSettings{BandType::Peak, 20.0f, 18.0f, 25.0f}).ok());

        FilterEffect filter(rate);
        AV_CHECK(filter.set_cutoff(20.0f).ok());
        AV_CHECK(filter.set_resonance(18.0f).ok());
        AV_CHECK(filter.set_type(FilterType::Highpass).ok());
        AV_CHECK(!filter.set_cutoff(0.46f * static_cast<float>(rate)).ok());

        DelayEffect delay(rate, 2000.0f);
        AV_CHECK(delay.set_time_ms(delay.max_time_ms()).ok());
        AV_CHECK(delay.set_feedback(kMaxFeedback).ok());
        AV_CHECK(delay.set_mix(1.0f).ok());

        std::vector<float> noise(4096 * 2);
        std::uint32_t seed = 12345;
        for (float& x : noise) {
            seed = seed * 1664525u + 1013904223u;
            x = (static_cast<float>(seed >> 8) / 8388608.0f) - 1.0f; // -1..1
        }
        const std::vector<float> original = noise;
        eq.process(AudioBufferView{noise.data(), 2, 4096}, TransportInfo{});
        filter.process(AudioBufferView{noise.data(), 2, 4096}, TransportInfo{});
        delay.process(AudioBufferView{noise.data(), 2, 4096}, TransportInfo{});
        AV_CHECK(all_finite(noise));
        AV_CHECK(noise != original);
    }
}

AV_TEST("Effect chain: gain then EQ (all bands off) then gain gives the product of the gains") {
    GainEffect first(kRate);
    GainEffect second(kRate);
    EqEffect eq(kRate);
    AV_CHECK(first.set_gain_db(-6.0f).ok());
    AV_CHECK(second.set_gain_db(-6.0f).ok());
    std::vector<float> stereo = stereo_of(std::vector<float>(4800, 1.0f));
    for (int pass = 0; pass < 2; ++pass) {
        run(first, stereo);
        run(eq, stereo);
        run(second, stereo);
    }
    // Four -6 dB gain stages in total (two per pass, two passes), so the result is -24 dB once the
    // gain ramps have settled.
    const double stage = std::pow(10.0, -6.0 / 20.0);
    AV_CHECK(std::fabs(stereo[2 * 4799] - stage * stage * stage * stage) < 1e-3);
}

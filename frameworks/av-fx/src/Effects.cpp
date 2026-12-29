#include "av/fx/Effects.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace av::fx {

using av::audio::AudioBufferView;
using av::audio::TransportInfo;
using av::core::Error;
using av::core::ErrorCode;
using av::core::Status;
using av::dsp::Biquad;

namespace {

constexpr std::size_t kStereo = 2;
constexpr float kMinBandGainDb = -24.0f;
constexpr float kMaxBandGainDb = 24.0f;
constexpr float kMinQ = 0.1f;
constexpr float kMaxQ = 18.0f;
constexpr float kMinFrequency = 20.0f;
constexpr double kMaxFrequencyRatio = 0.45;

Error make_error(ErrorCode code, const char* message) {
    return Error{code, message};
}

bool finite_in(float value, float low, float high) noexcept {
    return std::isfinite(value) && value >= low && value <= high;
}

bool frequency_ok(float frequency, double sample_rate) noexcept {
    return std::isfinite(frequency) && frequency >= kMinFrequency &&
           static_cast<double>(frequency) <= kMaxFrequencyRatio * sample_rate;
}

// 10 ms, never less than one sample.
std::uint32_t crossfade_length(std::uint32_t sample_rate) noexcept {
    return std::max<std::uint32_t>(1, sample_rate / 100u);
}

std::size_t ramp_samples(std::uint32_t sample_rate) noexcept {
    return static_cast<std::size_t>(crossfade_length(sample_rate));
}

float db_to_linear(float db) noexcept {
    if (db <= kMinGainDb) {
        return 0.0f;
    }
    return static_cast<float>(std::pow(10.0, static_cast<double>(db) / 20.0));
}

// Designs one EQ band on the control thread. Off gives a passthrough.
Biquad::Coefficients design_band(double sample_rate, const BandSettings& s) noexcept {
    Biquad b;
    switch (s.type) {
    case BandType::Off:
        b.set_passthrough();
        break;
    case BandType::Peak:
        b.set_peak(sample_rate, s.frequency, s.q, s.gain_db);
        break;
    case BandType::LowShelf:
        b.set_low_shelf(sample_rate, s.frequency, s.q, s.gain_db);
        break;
    case BandType::HighShelf:
        b.set_high_shelf(sample_rate, s.frequency, s.q, s.gain_db);
        break;
    }
    return b.coefficients();
}

// Largest delay in samples for a buffer of max_ms. Validates its inputs (see DelayEffect).
std::size_t validated_delay_samples(std::uint32_t sample_rate, float max_ms) {
    if (sample_rate < kMinSampleRate || sample_rate > kMaxSampleRate) {
        throw std::invalid_argument("DelayEffect: sample rate must be 8000..384000 Hz");
    }
    if (!std::isfinite(max_ms) || max_ms < 1.0f || max_ms > kMaxDelayMs) {
        throw std::invalid_argument("DelayEffect: max_ms must be finite and 1..2000");
    }
    const double samples = static_cast<double>(max_ms) * sample_rate / 1000.0;
    return std::max<std::size_t>(1, static_cast<std::size_t>(std::ceil(samples)));
}

} // namespace

// ---- GainEffect ---------------------------------------------------------------

GainEffect::GainEffect(std::uint32_t sample_rate) : gain_(1.0f, ramp_samples(sample_rate)) {}

Status GainEffect::set_gain_db(float gain_db) {
    if (!finite_in(gain_db, kMinGainDb, kMaxGainDb)) {
        return make_error(ErrorCode::OutOfRange, "gain must be -60..12 dB");
    }
    linear_.store(db_to_linear(gain_db), std::memory_order_relaxed);
    gain_db_.store(gain_db, std::memory_order_relaxed);
    return std::monostate{};
}

void GainEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    gain_.set_target(linear_.load(std::memory_order_relaxed));
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        const float g = gain_.next();
        stereo.data[2 * f] *= g;
        stereo.data[2 * f + 1] *= g;
    }
}

// ---- EqEffect -----------------------------------------------------------------

EqEffect::EqEffect(std::uint32_t sample_rate)
    : sample_rate_(static_cast<double>(sample_rate)),
      crossfade_samples_(crossfade_length(sample_rate)) {
    Snapshot initial{};
    for (std::size_t b = 0; b < kEqBands; ++b) {
        designed_[b] = design_band(sample_rate_, settings_[b]);
        initial.bands[b] = designed_[b];
        for (auto& channel : filters_[b]) {
            channel.load(designed_[b]);
        }
    }
    snapshot_.publish(initial);
}

Status EqEffect::set_band(std::size_t index, BandSettings settings) {
    if (index >= kEqBands) {
        return make_error(ErrorCode::OutOfRange, "no such EQ band");
    }
    const auto type = static_cast<std::uint8_t>(settings.type);
    if (type > static_cast<std::uint8_t>(BandType::HighShelf)) {
        return make_error(ErrorCode::InvalidArgument, "unknown band type");
    }
    if (!finite_in(settings.gain_db, kMinBandGainDb, kMaxBandGainDb)) {
        return make_error(ErrorCode::OutOfRange, "band gain must be -24..24 dB");
    }
    if (!std::isfinite(settings.q)) {
        return make_error(ErrorCode::OutOfRange, "Q must be finite");
    }
    if (settings.type == BandType::Peak) {
        if (!finite_in(settings.q, kMinQ, kMaxQ)) {
            return make_error(ErrorCode::OutOfRange, "Q must be 0.1..18");
        }
    } else if (settings.type == BandType::LowShelf || settings.type == BandType::HighShelf) {
        if (!finite_in(settings.q, kMinQ, 1.0f)) {
            return make_error(ErrorCode::OutOfRange, "shelf slope must be 0.1..1");
        }
    }
    if (settings.type != BandType::Off && !frequency_ok(settings.frequency, sample_rate_)) {
        return make_error(ErrorCode::OutOfRange,
                          "frequency must be 20 Hz up to 45 % of the sample rate");
    }

    std::lock_guard lock(control_mutex_);
    settings_[index] = settings;
    designed_[index] = design_band(sample_rate_, settings);
    Snapshot snapshot{};
    snapshot.bands = designed_;
    snapshot_.publish(snapshot);
    return std::monostate{};
}

BandSettings EqEffect::band(std::size_t index) const {
    if (index >= kEqBands) {
        return BandSettings{};
    }
    std::lock_guard lock(control_mutex_);
    return settings_[index];
}

void EqEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    if (reset_requested_.exchange(false, std::memory_order_acq_rel)) {
        for (auto& band : filters_) {
            for (auto& channel : band) {
                channel.reset();
            }
        }
    }
    if (snapshot_.refresh()) {
        const Snapshot& snapshot = snapshot_.current();
        for (std::size_t b = 0; b < kEqBands; ++b) {
            for (auto& channel : filters_[b]) {
                channel.set_coefficients(snapshot.bands[b], crossfade_samples_);
            }
        }
    }
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        for (std::size_t c = 0; c < kStereo; ++c) {
            float x = stereo.data[2 * f + c];
            for (std::size_t b = 0; b < kEqBands; ++b) {
                x = filters_[b][c].process(x);
            }
            stereo.data[2 * f + c] = x;
        }
    }
}

void EqEffect::reset() noexcept {
    reset_requested_.store(true, std::memory_order_release);
}

// ---- FilterEffect -------------------------------------------------------------

FilterEffect::FilterEffect(std::uint32_t sample_rate)
    : sample_rate_(static_cast<double>(sample_rate)),
      crossfade_samples_(crossfade_length(sample_rate)) {
    std::lock_guard lock(control_mutex_);
    const Biquad::Coefficients c = publish_locked();
    for (auto& channel : filters_) {
        channel.load(c);
    }
}

Biquad::Coefficients FilterEffect::publish_locked() {
    Biquad b;
    if (type_ == FilterType::Lowpass) {
        b.set_lowpass(sample_rate_, cutoff_, q_);
    } else {
        b.set_highpass(sample_rate_, cutoff_, q_);
    }
    Snapshot snapshot{};
    snapshot.coefficients = b.coefficients();
    snapshot_.publish(snapshot);
    return snapshot.coefficients;
}

Status FilterEffect::set_type(FilterType type) {
    if (static_cast<std::uint8_t>(type) > static_cast<std::uint8_t>(FilterType::Highpass)) {
        return make_error(ErrorCode::InvalidArgument, "unknown filter type");
    }
    std::lock_guard lock(control_mutex_);
    type_ = type;
    publish_locked();
    return std::monostate{};
}

Status FilterEffect::set_cutoff(float frequency) {
    if (!frequency_ok(frequency, sample_rate_)) {
        return make_error(ErrorCode::OutOfRange,
                          "cutoff must be 20 Hz up to 45 % of the sample rate");
    }
    std::lock_guard lock(control_mutex_);
    cutoff_ = frequency;
    publish_locked();
    return std::monostate{};
}

Status FilterEffect::set_resonance(float q) {
    if (!finite_in(q, kMinQ, kMaxQ)) {
        return make_error(ErrorCode::OutOfRange, "Q must be 0.1..18");
    }
    std::lock_guard lock(control_mutex_);
    q_ = q;
    publish_locked();
    return std::monostate{};
}

void FilterEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    if (reset_requested_.exchange(false, std::memory_order_acq_rel)) {
        for (auto& channel : filters_) {
            channel.reset();
        }
    }
    if (snapshot_.refresh()) {
        for (auto& channel : filters_) {
            channel.set_coefficients(snapshot_.current().coefficients, crossfade_samples_);
        }
    }
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        for (std::size_t c = 0; c < kStereo; ++c) {
            stereo.data[2 * f + c] = filters_[c].process(stereo.data[2 * f + c]);
        }
    }
}

void FilterEffect::reset() noexcept {
    reset_requested_.store(true, std::memory_order_release);
}

// ---- DelayEffect --------------------------------------------------------------

DelayEffect::DelayEffect(std::uint32_t sample_rate, float max_ms)
    : sample_rate_(sample_rate), max_delay_samples_(validated_delay_samples(sample_rate, max_ms)),
      left_(max_delay_samples_ + 1), right_(max_delay_samples_ + 1) {}

float DelayEffect::max_time_ms() const noexcept {
    const double exact = static_cast<double>(max_delay_samples_) * 1000.0 / sample_rate_;
    float value = static_cast<float>(exact);
    if (static_cast<double>(value) > exact) {
        value = std::nextafter(value, 0.0f);
    }
    return value;
}

Status DelayEffect::set_time_ms(float ms) {
    if (!std::isfinite(ms) || ms < 0.0f ||
        static_cast<double>(ms) > static_cast<double>(max_time_ms())) {
        return make_error(ErrorCode::OutOfRange, "delay time is outside the buffer");
    }
    time_ms_.store(ms, std::memory_order_relaxed);
    return std::monostate{};
}

Status DelayEffect::set_feedback(float feedback) {
    if (!finite_in(feedback, 0.0f, kMaxFeedback)) {
        return make_error(ErrorCode::OutOfRange, "feedback must be 0..0.95");
    }
    feedback_.store(feedback, std::memory_order_relaxed);
    return std::monostate{};
}

Status DelayEffect::set_mix(float mix) {
    if (!finite_in(mix, 0.0f, 1.0f)) {
        return make_error(ErrorCode::OutOfRange, "mix must be 0..1");
    }
    mix_.store(mix, std::memory_order_relaxed);
    return std::monostate{};
}

void DelayEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    if (reset_requested_.exchange(false, std::memory_order_acq_rel)) {
        left_.reset();
        right_.reset();
    }
    const double samples =
        static_cast<double>(time_ms_.load(std::memory_order_relaxed)) * sample_rate_ / 1000.0;
    // Clamp the delay to 1..max_delay_samples_ before converting, so a stray value can never
    // index outside the buffer. read(D - 1) before pushing frame n returns the input from D frames
    // earlier, so a delay of D >= 1 frames is exact.
    const double clamped =
        std::clamp(std::round(samples), 1.0, static_cast<double>(max_delay_samples_));
    const std::size_t tap = static_cast<std::size_t>(clamped) - 1;
    const float feedback = feedback_.load(std::memory_order_relaxed);
    const float mix = mix_.load(std::memory_order_relaxed);
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        const float xl = stereo.data[2 * f];
        const float xr = stereo.data[2 * f + 1];
        const float wl = left_.read(tap);
        const float wr = right_.read(tap);
        left_.push(xl + feedback * wl);
        right_.push(xr + feedback * wr);
        stereo.data[2 * f] = xl * (1.0f - mix) + wl * mix;
        stereo.data[2 * f + 1] = xr * (1.0f - mix) + wr * mix;
    }
}

void DelayEffect::reset() noexcept {
    reset_requested_.store(true, std::memory_order_release);
}

} // namespace av::fx

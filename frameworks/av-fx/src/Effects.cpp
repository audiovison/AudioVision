#include "av/fx/Effects.hpp"

#include <algorithm>
#include <cmath>

namespace av::fx {

using av::audio::AudioBufferView;
using av::audio::TransportInfo;
using av::core::Error;
using av::core::ErrorCode;
using av::core::Status;

namespace {

constexpr std::size_t kStereo = 2;

Error make_error(ErrorCode code, const char* message) {
    return Error{code, message};
}

bool finite_in(float value, float low, float high) noexcept {
    return std::isfinite(value) && value >= low && value <= high;
}

std::size_t ramp_samples(std::uint32_t sample_rate) noexcept {
    return std::max<std::size_t>(1, sample_rate / 100u);
}

float db_to_linear(float db) noexcept {
    if (db <= kMinGainDb) {
        return 0.0f;
    }
    return static_cast<float>(std::pow(10.0, static_cast<double>(db) / 20.0));
}

} // namespace

// ---- GainEffect ---------------------------------------------------------------

GainEffect::GainEffect(std::uint32_t sample_rate) : gain_(1.0f, ramp_samples(sample_rate)) {}

Status GainEffect::set_gain_db(float gain_db) {
    if (!finite_in(gain_db, kMinGainDb, kMaxGainDb)) {
        return make_error(ErrorCode::OutOfRange, "gain must be -60..12 dB");
    }
    gain_db_.store(gain_db, std::memory_order_relaxed);
    return std::monostate{};
}

void GainEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    gain_.set_target(db_to_linear(gain_db_.load(std::memory_order_relaxed)));
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        const float g = gain_.next();
        stereo.data[2 * f] *= g;
        stereo.data[2 * f + 1] *= g;
    }
}

// ---- EqEffect -----------------------------------------------------------------

EqEffect::EqEffect(std::uint32_t sample_rate) : sample_rate_(static_cast<double>(sample_rate)) {
    for (auto& band : params_) {
        band.frequency.store(1000.0f, std::memory_order_relaxed);
    }
}

Status EqEffect::set_band(std::size_t index, BandSettings settings) {
    if (index >= kEqBands) {
        return make_error(ErrorCode::OutOfRange, "no such EQ band");
    }
    const auto type = static_cast<std::uint8_t>(settings.type);
    if (type > static_cast<std::uint8_t>(BandType::HighShelf)) {
        return make_error(ErrorCode::InvalidArgument, "unknown band type");
    }
    if (!finite_in(settings.q, 0.1f, 18.0f)) {
        return make_error(ErrorCode::OutOfRange, "Q must be 0.1..18");
    }
    if (!finite_in(settings.gain_db, -24.0f, 24.0f)) {
        return make_error(ErrorCode::OutOfRange, "band gain must be -24..24 dB");
    }
    if (!std::isfinite(settings.frequency) || settings.frequency < 20.0f ||
        settings.frequency > 0.45 * sample_rate_) {
        return make_error(ErrorCode::OutOfRange,
                          "frequency must be 20 Hz up to 45 % of the sample rate");
    }
    BandParams& p = params_[index];
    p.type.store(type, std::memory_order_relaxed);
    p.frequency.store(settings.frequency, std::memory_order_relaxed);
    p.q.store(settings.q, std::memory_order_relaxed);
    p.gain_db.store(settings.gain_db, std::memory_order_relaxed);
    revision_.fetch_add(1, std::memory_order_release);
    return std::monostate{};
}

BandSettings EqEffect::band(std::size_t index) const noexcept {
    BandSettings out;
    if (index >= kEqBands) {
        return out;
    }
    const BandParams& p = params_[index];
    out.type = static_cast<BandType>(p.type.load(std::memory_order_relaxed));
    out.frequency = p.frequency.load(std::memory_order_relaxed);
    out.q = p.q.load(std::memory_order_relaxed);
    out.gain_db = p.gain_db.load(std::memory_order_relaxed);
    return out;
}

void EqEffect::reconfigure() noexcept {
    for (std::size_t b = 0; b < kEqBands; ++b) {
        const BandSettings s = band(b);
        active_[b] = s.type != BandType::Off;
        for (auto& filter : filters_[b]) {
            switch (s.type) {
            case BandType::Peak:
                filter.set_peak(sample_rate_, s.frequency, s.q, s.gain_db);
                break;
            case BandType::LowShelf:
                filter.set_low_shelf(sample_rate_, s.frequency, std::min<double>(s.q, 1.0),
                                     s.gain_db);
                break;
            case BandType::HighShelf:
                filter.set_high_shelf(sample_rate_, s.frequency, std::min<double>(s.q, 1.0),
                                      s.gain_db);
                break;
            case BandType::Off:
                filter.set_passthrough();
                break;
            }
        }
    }
}

void EqEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    const std::uint32_t revision = revision_.load(std::memory_order_acquire);
    if (revision != applied_revision_) {
        applied_revision_ = revision;
        reconfigure();
    }
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        for (std::size_t c = 0; c < kStereo; ++c) {
            float x = stereo.data[2 * f + c];
            for (std::size_t b = 0; b < kEqBands; ++b) {
                if (active_[b]) {
                    x = filters_[b][c].process(x);
                }
            }
            stereo.data[2 * f + c] = x;
        }
    }
}

void EqEffect::reset() noexcept {
    for (auto& band : filters_) {
        for (auto& filter : band) {
            filter.reset();
        }
    }
}

// ---- FilterEffect -------------------------------------------------------------

FilterEffect::FilterEffect(std::uint32_t sample_rate)
    : sample_rate_(static_cast<double>(sample_rate)) {}

Status FilterEffect::set_type(FilterType type) {
    if (static_cast<std::uint8_t>(type) > static_cast<std::uint8_t>(FilterType::Highpass)) {
        return make_error(ErrorCode::InvalidArgument, "unknown filter type");
    }
    type_.store(static_cast<std::uint8_t>(type), std::memory_order_relaxed);
    revision_.fetch_add(1, std::memory_order_release);
    return std::monostate{};
}

Status FilterEffect::set_cutoff(float frequency) {
    if (!std::isfinite(frequency) || frequency < 20.0f || frequency > 0.45 * sample_rate_) {
        return make_error(ErrorCode::OutOfRange,
                          "cutoff must be 20 Hz up to 45 % of the sample rate");
    }
    cutoff_.store(frequency, std::memory_order_relaxed);
    revision_.fetch_add(1, std::memory_order_release);
    return std::monostate{};
}

Status FilterEffect::set_resonance(float q) {
    if (!finite_in(q, 0.1f, 18.0f)) {
        return make_error(ErrorCode::OutOfRange, "Q must be 0.1..18");
    }
    q_.store(q, std::memory_order_relaxed);
    revision_.fetch_add(1, std::memory_order_release);
    return std::monostate{};
}

void FilterEffect::reconfigure() noexcept {
    const double cutoff = cutoff_.load(std::memory_order_relaxed);
    const double q = q_.load(std::memory_order_relaxed);
    const auto type = static_cast<FilterType>(type_.load(std::memory_order_relaxed));
    for (auto& filter : filters_) {
        if (type == FilterType::Lowpass) {
            filter.set_lowpass(sample_rate_, cutoff, q);
        } else {
            filter.set_highpass(sample_rate_, cutoff, q);
        }
    }
}

void FilterEffect::process(AudioBufferView stereo, const TransportInfo& /*transport*/) noexcept {
    if (stereo.channels != kStereo || stereo.empty()) {
        return;
    }
    const std::uint32_t revision = revision_.load(std::memory_order_acquire);
    if (revision != applied_revision_) {
        applied_revision_ = revision;
        reconfigure();
    }
    for (std::size_t f = 0; f < stereo.frames; ++f) {
        for (std::size_t c = 0; c < kStereo; ++c) {
            stereo.data[2 * f + c] = filters_[c].process(stereo.data[2 * f + c]);
        }
    }
}

void FilterEffect::reset() noexcept {
    for (auto& filter : filters_) {
        filter.reset();
    }
}

// ---- DelayEffect --------------------------------------------------------------

namespace {

std::size_t max_samples_for(std::uint32_t sample_rate, float max_ms) {
    return static_cast<std::size_t>(std::ceil(static_cast<double>(max_ms) * sample_rate / 1000.0)) +
           1;
}

} // namespace

DelayEffect::DelayEffect(std::uint32_t sample_rate, float max_ms)
    : sample_rate_(sample_rate),
      max_samples_(max_samples_for(sample_rate, std::clamp(max_ms, 1.0f, kMaxDelayMs))),
      left_(max_samples_), right_(max_samples_) {}

Status DelayEffect::set_time_ms(float ms) {
    const float max_ms =
        static_cast<float>(static_cast<double>(max_samples_ - 1) * 1000.0 / sample_rate_);
    if (!finite_in(ms, 0.0f, max_ms)) {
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
    const double samples =
        static_cast<double>(time_ms_.load(std::memory_order_relaxed)) * sample_rate_ / 1000.0;
    // read(k) returns the sample pushed k pushes ago, and zero is the most recent. Before pushing
    // frame n, read(D - 1) is the input from D frames earlier, so D >= 1 gives a delay of D frames.
    const std::size_t delay = std::clamp<std::size_t>(
        static_cast<std::size_t>(std::llround(samples)), 1, max_samples_ - 1);
    const std::size_t tap = delay - 1;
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
    left_.reset();
    right_.reset();
}

} // namespace av::fx

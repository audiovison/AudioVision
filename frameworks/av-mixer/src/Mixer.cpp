#include "av/mixer/Mixer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace av::mixer {

using av::audio::AudioBufferView;
using av::audio::ConstAudioBufferView;
using av::audio::TransportInfo;
using av::core::Error;
using av::core::ErrorCode;
using av::core::Result;
using av::core::Status;

static_assert(std::atomic<float>::is_always_lock_free, "parameters must be lock-free");
static_assert(std::atomic<bool>::is_always_lock_free, "parameters must be lock-free");
static_assert(std::atomic<int>::is_always_lock_free, "parameters must be lock-free");

namespace {

constexpr std::size_t kStereo = 2;

Error make_error(ErrorCode code, const char* message) {
    return Error{code, message};
}

bool valid_level(float value) noexcept {
    return std::isfinite(value) && value >= 0.0f && value <= kMaxLevel;
}

bool valid_pan(float value) noexcept {
    return std::isfinite(value) && value >= -1.0f && value <= 1.0f;
}

// Ramp for gain and pan changes: about 10 ms.
std::size_t ramp_samples(std::uint32_t sample_rate) noexcept {
    return std::max<std::size_t>(1, sample_rate / 100u);
}

void clear(float* data, std::size_t count) noexcept {
    std::fill_n(data, count, 0.0f);
}

void add_into(float* dst, const float* src, std::size_t count, float gain) noexcept {
    for (std::size_t i = 0; i < count; ++i) {
        dst[i] += src[i] * gain;
    }
}

} // namespace

PanGains constant_power_pan(float pan) noexcept {
    const float clamped = std::clamp(std::isfinite(pan) ? pan : 0.0f, -1.0f, 1.0f);
    const float theta = (clamped + 1.0f) * static_cast<float>(std::numbers::pi) / 4.0f;
    return PanGains{std::cos(theta), std::sin(theta)};
}

PanGains stereo_balance(float pan) noexcept {
    const float clamped = std::clamp(std::isfinite(pan) ? pan : 0.0f, -1.0f, 1.0f);
    return PanGains{clamped > 0.0f ? 1.0f - clamped : 1.0f, clamped < 0.0f ? 1.0f + clamped : 1.0f};
}

Result<std::unique_ptr<Mixer>> Mixer::create(std::uint32_t sample_rate, std::size_t strips,
                                             std::size_t groups, std::size_t max_frames) {
    if (sample_rate < 8000 || sample_rate > 768000) {
        return make_error(ErrorCode::OutOfRange, "sample rate must be 8000..768000 Hz");
    }
    if (strips == 0 || strips > kMaxStrips) {
        return make_error(ErrorCode::OutOfRange, "strip count must be 1..32");
    }
    if (groups > kMaxGroups) {
        return make_error(ErrorCode::OutOfRange, "group count must be 0..8");
    }
    if (max_frames == 0 || max_frames > (std::size_t{1} << 20)) {
        return make_error(ErrorCode::OutOfRange, "max_frames must be 1..1048576");
    }
    return std::unique_ptr<Mixer>(new Mixer(sample_rate, strips, groups, max_frames));
}

Mixer::Mixer(std::uint32_t sample_rate, std::size_t strips, std::size_t groups,
             std::size_t max_frames)
    : strips_(strips), groups_(groups), max_frames_(max_frames),
      strip_params_(std::make_unique<StripParams[]>(strips)),
      group_params_(std::make_unique<BusParams[]>(groups == 0 ? 1 : groups)),
      master_gain_(1.0f, ramp_samples(sample_rate)), strip_scratch_(max_frames * kStereo, 0.0f),
      group_buffers_(groups * max_frames * kStereo, 0.0f),
      aux_buffers_(kAuxBuses * max_frames * kStereo, 0.0f),
      master_buffer_(max_frames * kStereo, 0.0f) {
    strip_state_.reserve(strips);
    for (std::size_t i = 0; i < strips; ++i) {
        strip_state_.push_back(StripState{av::dsp::SmoothedValue(1.0f, ramp_samples(sample_rate)),
                                          av::dsp::SmoothedValue(1.0f, ramp_samples(sample_rate)),
                                          av::dsp::SmoothedValue(1.0f, ramp_samples(sample_rate)),
                                          av::dsp::LevelMeter{}});
    }
}

Mixer::~Mixer() = default;

Status Mixer::set_strip_gain(std::size_t strip, float gain) {
    if (strip >= strips_) {
        return make_error(ErrorCode::OutOfRange, "no such strip");
    }
    if (!valid_level(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be 0..4");
    }
    strip_params_[strip].gain.store(gain, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_strip_pan(std::size_t strip, float pan) {
    if (strip >= strips_) {
        return make_error(ErrorCode::OutOfRange, "no such strip");
    }
    if (!valid_pan(pan)) {
        return make_error(ErrorCode::OutOfRange, "pan must be -1..1");
    }
    strip_params_[strip].pan.store(pan, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_strip_mute(std::size_t strip, bool muted) {
    if (strip >= strips_) {
        return make_error(ErrorCode::OutOfRange, "no such strip");
    }
    strip_params_[strip].mute.store(muted, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_strip_solo(std::size_t strip, bool soloed) {
    if (strip >= strips_) {
        return make_error(ErrorCode::OutOfRange, "no such strip");
    }
    strip_params_[strip].solo.store(soloed, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_strip_send(std::size_t strip, std::size_t aux, float level) {
    if (strip >= strips_ || aux >= kAuxBuses) {
        return make_error(ErrorCode::OutOfRange, "no such strip or aux bus");
    }
    if (!valid_level(level)) {
        return make_error(ErrorCode::OutOfRange, "send level must be 0..4");
    }
    strip_params_[strip].sends[aux].store(level, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_strip_group(std::size_t strip, int group) {
    if (strip >= strips_) {
        return make_error(ErrorCode::OutOfRange, "no such strip");
    }
    if (group < -1 || group >= static_cast<int>(groups_)) {
        return make_error(ErrorCode::OutOfRange, "group must be -1 (master) or an existing group");
    }
    strip_params_[strip].group.store(group, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_strip_insert(std::size_t strip, std::size_t slot, Insert* insert) {
    if (strip >= strips_ || slot >= kInsertSlots) {
        return make_error(ErrorCode::OutOfRange, "no such strip or insert slot");
    }
    strip_params_[strip].inserts[slot].store(insert, std::memory_order_release);
    return std::monostate{};
}

Status Mixer::set_group_gain(std::size_t group, float gain) {
    if (group >= groups_) {
        return make_error(ErrorCode::OutOfRange, "no such group");
    }
    if (!valid_level(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be 0..4");
    }
    group_params_[group].gain.store(gain, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_group_mute(std::size_t group, bool muted) {
    if (group >= groups_) {
        return make_error(ErrorCode::OutOfRange, "no such group");
    }
    group_params_[group].mute.store(muted, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_aux_gain(std::size_t aux, float gain) {
    if (aux >= kAuxBuses) {
        return make_error(ErrorCode::OutOfRange, "no such aux bus");
    }
    if (!valid_level(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be 0..4");
    }
    aux_params_[aux].gain.store(gain, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_aux_mute(std::size_t aux, bool muted) {
    if (aux >= kAuxBuses) {
        return make_error(ErrorCode::OutOfRange, "no such aux bus");
    }
    aux_params_[aux].mute.store(muted, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_master_gain(float gain) {
    if (!valid_level(gain)) {
        return make_error(ErrorCode::OutOfRange, "gain must be 0..4");
    }
    master_params_.gain.store(gain, std::memory_order_relaxed);
    return std::monostate{};
}

Status Mixer::set_master_mute(bool muted) {
    master_params_.mute.store(muted, std::memory_order_relaxed);
    return std::monostate{};
}

float Mixer::strip_gain(std::size_t strip) const noexcept {
    return strip < strips_ ? strip_params_[strip].gain.load(std::memory_order_relaxed) : 0.0f;
}

float Mixer::strip_pan(std::size_t strip) const noexcept {
    return strip < strips_ ? strip_params_[strip].pan.load(std::memory_order_relaxed) : 0.0f;
}

bool Mixer::strip_muted(std::size_t strip) const noexcept {
    return strip < strips_ && strip_params_[strip].mute.load(std::memory_order_relaxed);
}

bool Mixer::strip_soloed(std::size_t strip) const noexcept {
    return strip < strips_ && strip_params_[strip].solo.load(std::memory_order_relaxed);
}

float Mixer::strip_send(std::size_t strip, std::size_t aux) const noexcept {
    if (strip >= strips_ || aux >= kAuxBuses) {
        return 0.0f;
    }
    return strip_params_[strip].sends[aux].load(std::memory_order_relaxed);
}

int Mixer::strip_group(std::size_t strip) const noexcept {
    return strip < strips_ ? strip_params_[strip].group.load(std::memory_order_relaxed) : -1;
}

float Mixer::master_gain() const noexcept {
    return master_params_.gain.load(std::memory_order_relaxed);
}

float Mixer::strip_peak(std::size_t strip) const noexcept {
    return strip < strips_ ? strip_params_[strip].peak.load(std::memory_order_relaxed) : 0.0f;
}

float Mixer::master_peak() const noexcept {
    return master_peak_.load(std::memory_order_relaxed);
}

bool Mixer::any_solo() const noexcept {
    for (std::size_t i = 0; i < strips_; ++i) {
        if (strip_params_[i].solo.load(std::memory_order_relaxed)) {
            return true;
        }
    }
    return false;
}

float* Mixer::group_buffer(std::size_t group) noexcept {
    return group_buffers_.data() + group * max_frames_ * kStereo;
}

float* Mixer::aux_buffer(std::size_t aux) noexcept {
    return aux_buffers_.data() + aux * max_frames_ * kStereo;
}

void Mixer::process(AudioBufferView output, std::span<const ConstAudioBufferView> strip_inputs,
                    const TransportInfo& transport) noexcept {
    if (output.empty()) {
        return;
    }
    if (output.channels != kStereo || output.frames > max_frames_) {
        clear(output.data, output.frames * output.channels);
        return;
    }
    const std::size_t frames = output.frames;
    const std::size_t count = frames * kStereo;
    float* master = master_buffer_.data();
    float* scratch = strip_scratch_.data();

    clear(master, count);
    for (std::size_t g = 0; g < groups_; ++g) {
        clear(group_buffer(g), count);
    }
    for (std::size_t a = 0; a < kAuxBuses; ++a) {
        clear(aux_buffer(a), count);
    }

    const bool solo_active = any_solo();
    for (std::size_t s = 0; s < strips_; ++s) {
        StripParams& params = strip_params_[s];
        StripState& state = strip_state_[s];
        const bool audible = !params.mute.load(std::memory_order_relaxed) &&
                             (!solo_active || params.solo.load(std::memory_order_relaxed));
        const ConstAudioBufferView input =
            s < strip_inputs.size() ? strip_inputs[s] : ConstAudioBufferView{};
        if (!audible || input.empty() || (input.channels != 1 && input.channels != kStereo)) {
            params.peak.store(0.0f, std::memory_order_relaxed);
            continue;
        }

        // 1. Copy to stereo scratch.
        if (input.channels == 1) {
            for (std::size_t f = 0; f < frames; ++f) {
                scratch[2 * f] = input.data[f];
                scratch[2 * f + 1] = input.data[f];
            }
        } else {
            std::copy_n(input.data, count, scratch);
        }

        // 2. Inserts, pre-fader, in slot order.
        for (std::size_t slot = 0; slot < kInsertSlots; ++slot) {
            if (Insert* insert = params.inserts[slot].load(std::memory_order_acquire)) {
                insert->process(AudioBufferView{scratch, kStereo, frames}, transport);
            }
        }

        // 3. Fader and pan, with smoothed gains.
        state.gain.set_target(params.gain.load(std::memory_order_relaxed));
        const float pan = std::clamp(params.pan.load(std::memory_order_relaxed), -1.0f, 1.0f);
        const PanGains law = input.channels == 1 ? constant_power_pan(pan) : stereo_balance(pan);
        state.pan_left.set_target(law.left);
        state.pan_right.set_target(law.right);
        for (std::size_t f = 0; f < frames; ++f) {
            const float gain = state.gain.next();
            scratch[2 * f] *= gain * state.pan_left.next();
            scratch[2 * f + 1] *= gain * state.pan_right.next();
        }

        // 4. Meter, post-fader.
        state.meter.process(scratch, count);
        params.peak.store(state.meter.peak(), std::memory_order_relaxed);

        // 5. Post-fader sends.
        for (std::size_t a = 0; a < kAuxBuses; ++a) {
            const float send = params.sends[a].load(std::memory_order_relaxed);
            if (send > 0.0f) {
                add_into(aux_buffer(a), scratch, count, send);
            }
        }

        // 6. Route to a group, or to the master.
        const int group = params.group.load(std::memory_order_relaxed);
        if (group >= 0 && static_cast<std::size_t>(group) < groups_) {
            add_into(group_buffer(static_cast<std::size_t>(group)), scratch, count, 1.0f);
        } else {
            add_into(master, scratch, count, 1.0f);
        }
    }

    // Groups to master.
    for (std::size_t g = 0; g < groups_; ++g) {
        if (!group_params_[g].mute.load(std::memory_order_relaxed)) {
            add_into(master, group_buffer(g), count,
                     group_params_[g].gain.load(std::memory_order_relaxed));
        }
    }
    // Aux returns to master.
    for (std::size_t a = 0; a < kAuxBuses; ++a) {
        if (!aux_params_[a].mute.load(std::memory_order_relaxed)) {
            add_into(master, aux_buffer(a), count,
                     aux_params_[a].gain.load(std::memory_order_relaxed));
        }
    }

    // Master gain, smoothed, then output.
    const bool master_muted = master_params_.mute.load(std::memory_order_relaxed);
    master_gain_.set_target(master_params_.gain.load(std::memory_order_relaxed));
    float* out = output.data;
    for (std::size_t f = 0; f < frames; ++f) {
        const float gain = master_muted ? 0.0f : master_gain_.next();
        out[2 * f] = master[2 * f] * gain;
        out[2 * f + 1] = master[2 * f + 1] * gain;
    }

    // Master meter, from the output.
    av::dsp::LevelMeter master_meter;
    master_meter.process(out, count);
    master_peak_.store(master_meter.peak(), std::memory_order_relaxed);
}

} // namespace av::mixer

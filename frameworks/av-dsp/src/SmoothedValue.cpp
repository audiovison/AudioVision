#include "av/dsp/SmoothedValue.hpp"

namespace av::dsp {

SmoothedValue::SmoothedValue(float initial, std::size_t ramp_samples) noexcept
    : current_(initial), target_(initial), ramp_samples_(ramp_samples) {}

void SmoothedValue::set_target(float target) noexcept {
    target_ = target;
    if (ramp_samples_ == 0) {
        current_ = target;
        remaining_ = 0;
        return;
    }
    remaining_ = ramp_samples_;
    step_ = (target_ - current_) / static_cast<float>(ramp_samples_);
}

float SmoothedValue::next() noexcept {
    if (remaining_ == 0) {
        return current_;
    }
    --remaining_;
    // The last step lands exactly on the target, which avoids accumulated rounding error.
    current_ = remaining_ == 0 ? target_ : current_ + step_;
    return current_;
}

} // namespace av::dsp

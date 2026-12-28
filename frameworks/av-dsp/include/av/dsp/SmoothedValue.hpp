#pragma once

#include <cstddef>

namespace av::dsp {

// A parameter that moves linearly to a target over a fixed number of samples.
// Used so that gain or frequency changes do not click.
//
// Not thread-safe: set_target() and next() must run on the same (audio) thread.
class SmoothedValue {
public:
    // `ramp_samples` is the length of the ramp. Zero means changes take effect immediately.
    SmoothedValue(float initial, std::size_t ramp_samples) noexcept;

    void set_target(float target) noexcept;
    // Returns the value for the next sample and advances the ramp by one sample.
    [[nodiscard]] float next() noexcept;

    [[nodiscard]] float current() const noexcept { return current_; }
    [[nodiscard]] float target() const noexcept { return target_; }
    [[nodiscard]] bool settled() const noexcept { return remaining_ == 0; }

private:
    float current_;
    float target_;
    float step_ = 0.0f;
    std::size_t remaining_ = 0;
    std::size_t ramp_samples_;
};

} // namespace av::dsp

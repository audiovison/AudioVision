#pragma once

#include "av/core/Memory.hpp"

#include <cstddef>

namespace av::dsp {

// Fixed-length delay for one channel. The storage is allocated once in the constructor.
// push() and read() never allocate, so they are safe on the real-time thread.
class DelayLine {
public:
    // `max_delay` is the largest delay in samples that read() may use. At least one sample is kept.
    // Throws std::length_error when max_delay is too large to store (max_delay + 1 must not
    // overflow).
    explicit DelayLine(std::size_t max_delay);

    // Writes the next input sample, which becomes the most recent one.
    void push(float sample) noexcept;
    // Returns the sample pushed `delay` pushes ago. Zero is the most recent sample.
    // Delays larger than max_delay() are clamped.
    [[nodiscard]] float read(std::size_t delay) const noexcept;

    void reset() noexcept;
    [[nodiscard]] std::size_t max_delay() const noexcept { return max_delay_; }

private:
    static std::size_t checked_slots(std::size_t max_delay);

    av::core::AlignedBuffer<float> buffer_;
    std::size_t max_delay_;
    std::size_t write_index_ = 0;
};

} // namespace av::dsp

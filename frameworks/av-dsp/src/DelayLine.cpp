#include "av/dsp/DelayLine.hpp"

#include <algorithm>
#include <limits>
#include <stdexcept>

namespace av::dsp {

std::size_t DelayLine::checked_slots(std::size_t max_delay) {
    if (max_delay >= std::numeric_limits<std::size_t>::max() - 1) {
        throw std::length_error("DelayLine: max_delay is too large");
    }
    return max_delay + 1;
}

DelayLine::DelayLine(std::size_t max_delay)
    : buffer_(checked_slots(max_delay)), max_delay_(max_delay) {}

void DelayLine::push(float sample) noexcept {
    buffer_[write_index_] = sample;
    write_index_ = (write_index_ + 1) % buffer_.size();
}

float DelayLine::read(std::size_t delay) const noexcept {
    const std::size_t clamped = std::min(delay, max_delay_);
    // write_index_ points at the slot for the next push, so the most recent sample sits one before
    // it.
    const std::size_t size = buffer_.size();
    const std::size_t index = (write_index_ + size - 1 - clamped % size) % size;
    return buffer_[index];
}

void DelayLine::reset() noexcept {
    std::fill(buffer_.data(), buffer_.data() + buffer_.size(), 0.0f);
    write_index_ = 0;
}

} // namespace av::dsp

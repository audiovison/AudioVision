#include "av/dsp/DelayLine.hpp"

#include <algorithm>

namespace av::dsp {

DelayLine::DelayLine(std::size_t max_delay) : buffer_(max_delay + 1), max_delay_(max_delay) {}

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

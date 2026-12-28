#pragma once

#include <chrono>
#include <cstdint>

namespace av::core {

// Measures elapsed time with a monotonic clock. Suitable for profiling on any thread.
class Stopwatch {
public:
    using Clock = std::chrono::steady_clock;

    Stopwatch() noexcept : start_(Clock::now()) {}

    void restart() noexcept { start_ = Clock::now(); }

    [[nodiscard]] std::int64_t elapsed_ns() const noexcept {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(Clock::now() - start_).count();
    }

    [[nodiscard]] double elapsed_seconds() const noexcept {
        return static_cast<double>(elapsed_ns()) * 1e-9;
    }

private:
    Clock::time_point start_;
};

} // namespace av::core

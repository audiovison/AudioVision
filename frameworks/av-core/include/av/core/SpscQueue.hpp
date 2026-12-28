#pragma once

#include "av/core/Memory.hpp"

#include <atomic>
#include <cstddef>
#include <type_traits>

namespace av::core {

namespace detail {

[[nodiscard]] constexpr std::size_t next_power_of_two(std::size_t value) noexcept {
    std::size_t result = 1;
    while (result < value) {
        result <<= 1;
    }
    return result;
}

} // namespace detail

// Single-producer, single-consumer lock-free ring buffer.
//
// Real-time safety:
//  - try_push() and try_pop() never allocate, never block and never throw.
//  - Storage is allocated once in the constructor (setup time).
//  - Exactly one thread may call try_push() and exactly one (possibly different)
//    thread may call try_pop().
//
// This is the intended channel between the UI/control thread and the audio thread.
#if defined(_MSC_VER)
// The padding that C4324 reports is intentional: it separates the producer and consumer indices.
#pragma warning(push)
#pragma warning(disable : 4324)
#endif

template <class T> class SpscQueue {
    static_assert(std::is_trivially_copyable_v<T>,
                  "SpscQueue requires trivially copyable elements");
    static_assert(std::atomic<std::size_t>::is_always_lock_free,
                  "SpscQueue requires lock-free atomics");

public:
    // The effective capacity is `min_capacity` rounded up to the next power of two (minimum 1).
    explicit SpscQueue(std::size_t min_capacity)
        : slots_(detail::next_power_of_two(min_capacity == 0 ? 1 : min_capacity)),
          mask_(slots_.size() - 1) {}

    SpscQueue(const SpscQueue &) = delete;
    SpscQueue &operator=(const SpscQueue &) = delete;

    // Returns false when the queue is full. The value is not stored in that case.
    [[nodiscard]] bool try_push(const T &value) noexcept {
        const std::size_t write = write_.load(std::memory_order_relaxed);
        const std::size_t read = read_.load(std::memory_order_acquire);
        if (write - read == slots_.size()) {
            return false;
        }
        slots_[write & mask_] = value;
        write_.store(write + 1, std::memory_order_release);
        return true;
    }

    // Returns false when the queue is empty. `out` is only written on success.
    [[nodiscard]] bool try_pop(T &out) noexcept {
        const std::size_t read = read_.load(std::memory_order_relaxed);
        const std::size_t write = write_.load(std::memory_order_acquire);
        if (read == write) {
            return false;
        }
        out = slots_[read & mask_];
        read_.store(read + 1, std::memory_order_release);
        return true;
    }

    [[nodiscard]] std::size_t capacity() const noexcept { return slots_.size(); }

    // Approximate, because producer and consumer may run concurrently.
    [[nodiscard]] std::size_t size_approx() const noexcept {
        return write_.load(std::memory_order_acquire) - read_.load(std::memory_order_acquire);
    }

private:
    AlignedBuffer<T> slots_;
    std::size_t mask_;
    // Keep producer and consumer indices on separate cache lines to avoid false sharing.
    alignas(64) std::atomic<std::size_t> write_{0};
    alignas(64) std::atomic<std::size_t> read_{0};
};

#if defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace av::core

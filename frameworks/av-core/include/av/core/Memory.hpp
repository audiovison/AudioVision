#pragma once

#include <algorithm>
#include <cstddef>
#include <limits>
#include <new>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace av::core {

[[nodiscard]] constexpr bool is_power_of_two(std::size_t value) noexcept {
    return value != 0 && (value & (value - 1)) == 0;
}

// Returns nullptr when the alignment is not a power of two or the allocation fails.
// Release the memory with free_aligned(). Allocation is not real-time safe; call it during setup.
[[nodiscard]] void *allocate_aligned(std::size_t bytes, std::size_t alignment) noexcept;
void free_aligned(void *ptr) noexcept;

// Owning, move-only, fixed-size buffer with guaranteed alignment.
// Intended for audio sample buffers: allocate during setup, then use it in the audio callback
// without allocating again. Element types must be trivially copyable.
template <class T> class AlignedBuffer {
    static_assert(std::is_trivially_copyable_v<T>,
                  "AlignedBuffer requires trivially copyable elements");

public:
    static constexpr std::size_t kDefaultAlignment = 64;

    AlignedBuffer() noexcept = default;

    // Allocates and zero-initialises `count` elements. Throws std::bad_alloc or
    // std::invalid_argument when the request cannot be satisfied.
    explicit AlignedBuffer(std::size_t count, std::size_t alignment = kDefaultAlignment)
        : size_(count) {
        if (!is_power_of_two(alignment)) {
            throw std::invalid_argument("AlignedBuffer alignment must be a power of two");
        }
        if (count == 0) {
            return;
        }
        if (count > std::numeric_limits<std::size_t>::max() / sizeof(T)) {
            throw std::bad_array_new_length{};
        }
        data_ = static_cast<T *>(allocate_aligned(count * sizeof(T), alignment));
        if (data_ == nullptr) {
            throw std::bad_alloc{};
        }
        std::fill_n(data_, count, T{});
    }

    AlignedBuffer(AlignedBuffer &&other) noexcept
        : data_(std::exchange(other.data_, nullptr)), size_(std::exchange(other.size_, 0)) {}

    AlignedBuffer &operator=(AlignedBuffer &&other) noexcept {
        if (this != &other) {
            release();
            data_ = std::exchange(other.data_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        return *this;
    }

    AlignedBuffer(const AlignedBuffer &) = delete;
    AlignedBuffer &operator=(const AlignedBuffer &) = delete;

    ~AlignedBuffer() { release(); }

    [[nodiscard]] T *data() noexcept { return data_; }
    [[nodiscard]] const T *data() const noexcept { return data_; }
    [[nodiscard]] std::size_t size() const noexcept { return size_; }
    [[nodiscard]] bool empty() const noexcept { return size_ == 0; }

    [[nodiscard]] T &operator[](std::size_t index) noexcept { return data_[index]; }
    [[nodiscard]] const T &operator[](std::size_t index) const noexcept { return data_[index]; }

    [[nodiscard]] T *begin() noexcept { return data_; }
    [[nodiscard]] T *end() noexcept { return data_ + size_; }
    [[nodiscard]] const T *begin() const noexcept { return data_; }
    [[nodiscard]] const T *end() const noexcept { return data_ + size_; }

    void fill(const T &value) noexcept { std::fill_n(data_, size_, value); }

private:
    void release() noexcept {
        free_aligned(data_);
        data_ = nullptr;
        size_ = 0;
    }

    T *data_ = nullptr;
    std::size_t size_ = 0;
};

} // namespace av::core

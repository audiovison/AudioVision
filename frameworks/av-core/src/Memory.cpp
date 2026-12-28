#include "av/core/Memory.hpp"

#if defined(_WIN32)
#include <malloc.h>
#else
#include <stdlib.h>
#endif

namespace av::core {

void *allocate_aligned(std::size_t bytes, std::size_t alignment) noexcept {
    if (!is_power_of_two(alignment) || alignment < sizeof(void *)) {
        return nullptr;
    }
    // Zero-byte requests still return a unique, freeable pointer.
    const std::size_t size = bytes == 0 ? 1 : bytes;

#if defined(_WIN32)
    return _aligned_malloc(size, alignment);
#else
    void *result = nullptr;
    if (posix_memalign(&result, alignment, size) != 0) {
        return nullptr;
    }
    return result;
#endif
}

void free_aligned(void *ptr) noexcept {
#if defined(_WIN32)
    _aligned_free(ptr);
#else
    free(ptr);
#endif
}

} // namespace av::core

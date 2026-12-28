#include "av/core/Threading.hpp"

#include <cstddef>
#include <cstring>

#if defined(__linux__)
#include <pthread.h>
#endif

namespace av::core {

bool set_current_thread_name(std::string_view name) noexcept {
#if defined(__linux__)
    // Linux limits thread names to 15 characters plus the terminator.
    char buffer[16] = {};
    const std::size_t length = name.size() < 15 ? name.size() : 15;
    std::memcpy(buffer, name.data(), length);
    return pthread_setname_np(pthread_self(), buffer) == 0;
#else
    (void)name;
    return false;
#endif
}

ManualResetEvent::ManualResetEvent(bool signaled) : signaled_(signaled) {}

void ManualResetEvent::set() noexcept {
    {
        std::lock_guard lock(mutex_);
        signaled_ = true;
    }
    cv_.notify_all();
}

void ManualResetEvent::reset() noexcept {
    std::lock_guard lock(mutex_);
    signaled_ = false;
}

bool ManualResetEvent::is_set() const noexcept {
    std::lock_guard lock(mutex_);
    return signaled_;
}

void ManualResetEvent::wait() {
    std::unique_lock lock(mutex_);
    cv_.wait(lock, [this] { return signaled_; });
}

bool ManualResetEvent::wait_for(std::chrono::milliseconds timeout) {
    std::unique_lock lock(mutex_);
    return cv_.wait_for(lock, timeout, [this] { return signaled_; });
}

} // namespace av::core

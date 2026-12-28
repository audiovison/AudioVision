#pragma once

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <string_view>

namespace av::core {

// Names the calling thread for debuggers and profilers.
// Returns true when the platform accepted the name. Implemented on Linux (pthread_setname_np)
// and Windows 10 1607+ (SetThreadDescription). Other platforms return false.
bool set_current_thread_name(std::string_view name) noexcept;

// Manual-reset event: once set, every waiter is released until reset() is called.
// This is a blocking primitive for control threads. Never wait on it from the audio callback.
class ManualResetEvent {
public:
    explicit ManualResetEvent(bool signaled = false);

    void set() noexcept;
    void reset() noexcept;
    [[nodiscard]] bool is_set() const noexcept;

    void wait();
    // Returns true when the event became set within `timeout`.
    [[nodiscard]] bool wait_for(std::chrono::milliseconds timeout);

private:
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    bool signaled_;
};

} // namespace av::core

#include "av/core/Threading.hpp"

#include <cstddef>
#include <cstring>

#if defined(__linux__)
#include <pthread.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <string>
#include <windows.h>
#endif

namespace av::core {

bool set_current_thread_name(std::string_view name) noexcept {
#if defined(__linux__)
    // Linux limits thread names to 15 characters plus the terminator.
    char buffer[16] = {};
    const std::size_t length = name.size() < 15 ? name.size() : 15;
    std::memcpy(buffer, name.data(), length);
    return pthread_setname_np(pthread_self(), buffer) == 0;
#elif defined(_WIN32)
    // SetThreadDescription exists on Windows 10 1607 and later. It is looked up at run time so
    // that the binary still starts on older systems.
    using SetThreadDescriptionFn = HRESULT(WINAPI*)(HANDLE, PCWSTR);

    const auto text_length = static_cast<int>(name.size());
    const int wide_length = MultiByteToWideChar(CP_UTF8, 0, name.data(), text_length, nullptr, 0);
    if (wide_length <= 0) {
        return false;
    }
    std::wstring wide(static_cast<std::size_t>(wide_length), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, name.data(), text_length, wide.data(), wide_length);

    const FARPROC proc = GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "SetThreadDescription");
    if (proc == nullptr) {
        return false;
    }
    const auto set_description =
        reinterpret_cast<SetThreadDescriptionFn>(reinterpret_cast<void*>(proc));
    return SUCCEEDED(set_description(GetCurrentThread(), wide.c_str()));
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

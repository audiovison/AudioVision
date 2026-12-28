#include "av/core/Log.hpp"

#include <atomic>
#include <cstdio>
#include <mutex>
#include <utility>

namespace av::core {

namespace {

std::mutex g_sink_mutex;
LogSink g_sink;
std::atomic<LogLevel> g_level{LogLevel::Info};

} // namespace

std::string_view to_string(LogLevel level) noexcept {
    switch (level) {
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warning:
        return "WARN";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Off:
        return "OFF";
    }
    return "UNKNOWN";
}

void Logger::set_sink(LogSink sink) {
    std::lock_guard lock(g_sink_mutex);
    g_sink = std::move(sink);
}

void Logger::set_level(LogLevel level) noexcept {
    g_level.store(level, std::memory_order_relaxed);
}

LogLevel Logger::level() noexcept {
    return g_level.load(std::memory_order_relaxed);
}

void Logger::write(LogLevel level, std::string_view message) {
    if (level < g_level.load(std::memory_order_relaxed) || level == LogLevel::Off) {
        return;
    }

    std::lock_guard lock(g_sink_mutex);
    if (g_sink) {
        g_sink(level, message);
        return;
    }

    // Default sink: stderr with a level prefix.
    std::fprintf(stderr, "[%.*s] %.*s\n", static_cast<int>(to_string(level).size()),
                 to_string(level).data(), static_cast<int>(message.size()), message.data());
}

} // namespace av::core

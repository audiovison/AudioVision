#pragma once

#include <cstdint>
#include <functional>
#include <string_view>

namespace av::core {

enum class LogLevel : std::uint8_t {
    Trace,
    Debug,
    Info,
    Warning,
    Error,
    Off,
};

[[nodiscard]] std::string_view to_string(LogLevel level) noexcept;

// A sink receives fully formatted, already-filtered messages.
// Sinks run on the calling thread and must not be used from the audio
// callback (see docs/engineering/real-time-rules.md).
using LogSink = std::function<void(LogLevel, std::string_view message)>;

class Logger {
public:
    // Replaces the active sink. Passing an empty function disables output.
    static void set_sink(LogSink sink);
    static void set_level(LogLevel level) noexcept;
    [[nodiscard]] static LogLevel level() noexcept;

    static void write(LogLevel level, std::string_view message);

    static void trace(std::string_view message) { write(LogLevel::Trace, message); }
    static void debug(std::string_view message) { write(LogLevel::Debug, message); }
    static void info(std::string_view message) { write(LogLevel::Info, message); }
    static void warning(std::string_view message) { write(LogLevel::Warning, message); }
    static void error(std::string_view message) { write(LogLevel::Error, message); }
};

} // namespace av::core

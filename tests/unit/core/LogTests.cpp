#include "MiniTest.hpp"
#include "av/core/Log.hpp"

#include <string>
#include <vector>

namespace {

struct Captured {
    av::core::LogLevel level{av::core::LogLevel::Trace};
    std::string message;
};

std::vector<Captured> g_captured;

void capture_sink(av::core::LogLevel level, std::string_view message) {
    g_captured.push_back({level, std::string(message)});
}

// Restores global logger state after each test body.
struct LoggerStateGuard {
    av::core::LogLevel previous_level;
    LoggerStateGuard() : previous_level(av::core::Logger::level()) {
        g_captured.clear();
        av::core::Logger::set_sink(&capture_sink);
    }
    ~LoggerStateGuard() {
        av::core::Logger::set_sink({});
        av::core::Logger::set_level(previous_level);
    }
};

} // namespace

AV_TEST("Logger delivers messages at or above the active level") {
    LoggerStateGuard guard;
    av::core::Logger::set_level(av::core::LogLevel::Info);

    av::core::Logger::debug("hidden");
    av::core::Logger::info("visible");
    av::core::Logger::error("also visible");

    AV_CHECK_EQ(g_captured.size(), std::size_t{2});
    if (g_captured.size() == 2) {
        AV_CHECK(g_captured[0].level == av::core::LogLevel::Info);
        AV_CHECK_EQ(g_captured[0].message, std::string("visible"));
        AV_CHECK(g_captured[1].level == av::core::LogLevel::Error);
    }
}

AV_TEST("Logger Off level suppresses all output") {
    LoggerStateGuard guard;
    av::core::Logger::set_level(av::core::LogLevel::Off);

    av::core::Logger::error("should not appear");

    AV_CHECK(g_captured.empty());
}

AV_TEST("to_string returns stable level names") {
    AV_CHECK_EQ(av::core::to_string(av::core::LogLevel::Warning), std::string_view("WARN"));
    AV_CHECK_EQ(av::core::to_string(av::core::LogLevel::Error), std::string_view("ERROR"));
}

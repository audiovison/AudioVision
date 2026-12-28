#include "MiniTest.hpp"
#include "av/core/Stopwatch.hpp"
#include "av/core/Threading.hpp"

#include <chrono>
#include <thread>

using namespace std::chrono_literals;

AV_TEST("ManualResetEvent times out when never set") {
    av::core::ManualResetEvent event(false);
    AV_CHECK(!event.wait_for(10ms));
    AV_CHECK(!event.is_set());
}

AV_TEST("ManualResetEvent releases a waiter set from another thread") {
    av::core::ManualResetEvent event(false);
    std::thread setter([&event] {
        std::this_thread::sleep_for(20ms);
        event.set();
    });
    AV_CHECK(event.wait_for(5s));
    setter.join();
    AV_CHECK(event.is_set());
}

AV_TEST("ManualResetEvent stays set until reset") {
    av::core::ManualResetEvent event(true);
    AV_CHECK(event.wait_for(0ms));
    event.reset();
    AV_CHECK(!event.wait_for(5ms));
}

AV_TEST("set_current_thread_name succeeds on Linux and Windows") {
#if defined(__linux__) || defined(_WIN32)
    AV_CHECK(av::core::set_current_thread_name("av-test-thread-with-a-long-name"));
#else
    AV_CHECK(!av::core::set_current_thread_name("av-test"));
#endif
}

AV_TEST("Stopwatch measures non-negative, non-decreasing time") {
    av::core::Stopwatch watch;
    const auto first = watch.elapsed_ns();
    std::this_thread::sleep_for(2ms);
    const auto second = watch.elapsed_ns();
    AV_CHECK(first >= 0);
    AV_CHECK(second >= first);
    AV_CHECK(watch.elapsed_seconds() > 0.0);
}

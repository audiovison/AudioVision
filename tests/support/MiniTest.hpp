#pragma once

// Minimal dependency-free test framework for M00.
// Chosen to avoid an external test dependency at the foundation stage
// (see docs/engineering/dependency-policy.md). It may be replaced by
// GoogleTest in a later milestone via an approved ADR.

#include <chrono>
#include <cstdio>
#include <functional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace avtest {

struct TestCase {
    const char* name;
    std::function<void()> body;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failure_count() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> body) {
        registry().push_back({name, std::move(body)});
    }
};

inline void report_failure(const char* file, int line, const std::string& message) {
    ++failure_count();
    std::fprintf(stderr, "  FAILED %s:%d: %s\n", file, line, message.c_str());
}

// Polls `pred` until it returns true or `timeout` elapses. Returns the final result of `pred`.
template <class Predicate> bool wait_until(Predicate pred, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (std::chrono::steady_clock::now() < deadline) {
        if (pred()) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return pred();
}

} // namespace avtest

#define AV_TEST_CONCAT_INNER(a, b) a##b
#define AV_TEST_CONCAT(a, b) AV_TEST_CONCAT_INNER(a, b)

#define AV_TEST(name)                                                                              \
    static void AV_TEST_CONCAT(av_test_fn_, __LINE__)();                                           \
    static const avtest::Registrar AV_TEST_CONCAT(av_test_reg_, __LINE__)(                         \
        name, &AV_TEST_CONCAT(av_test_fn_, __LINE__));                                             \
    static void AV_TEST_CONCAT(av_test_fn_, __LINE__)()

#define AV_CHECK(cond)                                                                             \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            avtest::report_failure(__FILE__, __LINE__, "CHECK(" #cond ") failed");                 \
        }                                                                                          \
    } while (0)

#define AV_CHECK_EQ(actual, expected)                                                              \
    do {                                                                                           \
        if (!((actual) == (expected))) {                                                           \
            avtest::report_failure(__FILE__, __LINE__,                                             \
                                   "CHECK_EQ(" #actual ", " #expected ") failed");                 \
        }                                                                                          \
    } while (0)

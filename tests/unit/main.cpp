#include "MiniTest.hpp"

#include <cstdio>

int main() {
    int failed_tests = 0;
    for (const auto &test : avtest::registry()) {
        const int before = avtest::failure_count();
        std::printf("[ RUN      ] %s\n", test.name);
        test.body();
        if (avtest::failure_count() == before) {
            std::printf("[       OK ] %s\n", test.name);
        } else {
            std::printf("[  FAILED  ] %s\n", test.name);
            ++failed_tests;
        }
    }

    std::printf("\n%zu test(s) run, %d failed, %d assertion failure(s)\n",
                avtest::registry().size(), failed_tests, avtest::failure_count());
    return (failed_tests == 0 && avtest::failure_count() == 0) ? 0 : 1;
}

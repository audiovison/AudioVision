#include "MiniTest.hpp"
#include "av/core/SpscQueue.hpp"

#include <cstddef>
#include <thread>

AV_TEST("SpscQueue capacity rounds up to a power of two") {
    av::core::SpscQueue<int> q(5);
    AV_CHECK_EQ(q.capacity(), std::size_t{8});
    av::core::SpscQueue<int> minimal(0);
    AV_CHECK_EQ(minimal.capacity(), std::size_t{1});
}

AV_TEST("SpscQueue pops in FIFO order and reports empty") {
    av::core::SpscQueue<int> q(4);
    AV_CHECK(q.try_push(1));
    AV_CHECK(q.try_push(2));
    AV_CHECK(q.try_push(3));

    int value = 0;
    AV_CHECK(q.try_pop(value));
    AV_CHECK_EQ(value, 1);
    AV_CHECK(q.try_pop(value));
    AV_CHECK_EQ(value, 2);
    AV_CHECK(q.try_pop(value));
    AV_CHECK_EQ(value, 3);
    AV_CHECK(!q.try_pop(value));
}

AV_TEST("SpscQueue rejects pushes when full") {
    av::core::SpscQueue<int> q(2);
    AV_CHECK(q.try_push(10));
    AV_CHECK(q.try_push(20));
    AV_CHECK(!q.try_push(30));
    AV_CHECK_EQ(q.size_approx(), std::size_t{2});

    int value = 0;
    AV_CHECK(q.try_pop(value));
    AV_CHECK(q.try_push(30));
}

AV_TEST("SpscQueue transfers 200000 items in order between two threads") {
    constexpr std::size_t kCount = 200000;
    av::core::SpscQueue<std::size_t> queue(1024);
    std::size_t order_errors = 0;

    std::thread consumer([&] {
        std::size_t expected = 0;
        while (expected < kCount) {
            std::size_t value = 0;
            if (queue.try_pop(value)) {
                if (value != expected) {
                    ++order_errors;
                }
                ++expected;
            } else {
                std::this_thread::yield();
            }
        }
    });

    for (std::size_t i = 0; i < kCount; ++i) {
        while (!queue.try_push(i)) {
            std::this_thread::yield();
        }
    }
    consumer.join();

    AV_CHECK_EQ(order_errors, std::size_t{0});
    AV_CHECK_EQ(queue.size_approx(), std::size_t{0});
}

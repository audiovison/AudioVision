#include "MiniTest.hpp"
#include "av/core/Events.hpp"

#include <string>

AV_TEST("Signal delivers arguments to every connected slot") {
    av::core::Signal<int, std::string> signal;
    int total = 0;
    std::string last;
    signal.connect([&](int v, const std::string &s) {
        total += v;
        last = s;
    });
    signal.connect([&](int v, const std::string &) { total += v * 10; });

    signal.emit(2, "hello");

    AV_CHECK_EQ(total, 22);
    AV_CHECK_EQ(last, std::string("hello"));
}

AV_TEST("Signal disconnect stops delivery to that slot only") {
    av::core::Signal<int> signal;
    int a_calls = 0;
    int b_calls = 0;
    const auto id_a = signal.connect([&](int) { ++a_calls; });
    signal.connect([&](int) { ++b_calls; });

    AV_CHECK(signal.disconnect(id_a));
    AV_CHECK(!signal.disconnect(id_a));
    signal.emit(1);

    AV_CHECK_EQ(a_calls, 0);
    AV_CHECK_EQ(b_calls, 1);
    AV_CHECK_EQ(signal.slot_count(), std::size_t{1});
}

AV_TEST("ScopedConnection disconnects when it goes out of scope") {
    av::core::Signal<> signal;
    int calls = 0;
    {
        auto connection = signal.connect_scoped([&] { ++calls; });
        signal.emit();
        AV_CHECK_EQ(calls, 1);
    }
    signal.emit();
    AV_CHECK_EQ(calls, 1);
    AV_CHECK_EQ(signal.slot_count(), std::size_t{0});
}

AV_TEST("Signal slot may disconnect itself during emit") {
    av::core::Signal<> signal;
    int calls = 0;
    av::core::Signal<>::ConnectionId self_id = 0;
    self_id = signal.connect([&] {
        ++calls;
        signal.disconnect(self_id);
    });

    signal.emit();
    signal.emit();

    AV_CHECK_EQ(calls, 1);
}

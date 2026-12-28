#include "MiniTest.hpp"
#include "av/core/Memory.hpp"

#include <cstdint>
#include <stdexcept>
#include <utility>

AV_TEST("is_power_of_two classifies values") {
    AV_CHECK(av::core::is_power_of_two(1));
    AV_CHECK(av::core::is_power_of_two(64));
    AV_CHECK(!av::core::is_power_of_two(0));
    AV_CHECK(!av::core::is_power_of_two(48));
}

AV_TEST("allocate_aligned rejects invalid alignments") {
    AV_CHECK(av::core::allocate_aligned(16, 3) == nullptr);
    AV_CHECK(av::core::allocate_aligned(16, 0) == nullptr);
}

AV_TEST("allocate_aligned returns memory aligned to the request") {
    void *p = av::core::allocate_aligned(1024, 64);
    AV_CHECK(p != nullptr);
    AV_CHECK_EQ(reinterpret_cast<std::uintptr_t>(p) % 64, std::uintptr_t{0});
    av::core::free_aligned(p);
}

AV_TEST("AlignedBuffer is aligned, sized and zero-initialised") {
    av::core::AlignedBuffer<float> buffer(512);
    AV_CHECK_EQ(buffer.size(), std::size_t{512});
    AV_CHECK(reinterpret_cast<std::uintptr_t>(buffer.data()) % 64 == 0);
    bool all_zero = true;
    for (float sample : buffer) {
        all_zero = all_zero && sample == 0.0f;
    }
    AV_CHECK(all_zero);
}

AV_TEST("AlignedBuffer fill writes every element") {
    av::core::AlignedBuffer<float> buffer(32);
    buffer.fill(0.5f);
    bool all_half = true;
    for (float sample : buffer) {
        all_half = all_half && sample == 0.5f;
    }
    AV_CHECK(all_half);
}

AV_TEST("AlignedBuffer move leaves the source empty") {
    av::core::AlignedBuffer<int> a(8);
    a.fill(3);
    av::core::AlignedBuffer<int> b(std::move(a));
    AV_CHECK_EQ(b.size(), std::size_t{8});
    AV_CHECK_EQ(b[7], 3);
    AV_CHECK(a.empty());
    AV_CHECK(a.data() == nullptr);
}

AV_TEST("AlignedBuffer rejects a non power-of-two alignment") {
    bool threw = false;
    try {
        av::core::AlignedBuffer<int> bad(8, 24);
    } catch (const std::invalid_argument &) {
        threw = true;
    }
    AV_CHECK(threw);
}

AV_TEST("Zero-length AlignedBuffer is valid and empty") {
    av::core::AlignedBuffer<float> empty(0);
    AV_CHECK(empty.empty());
    AV_CHECK(empty.begin() == empty.end());
}

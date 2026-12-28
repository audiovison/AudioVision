#include "MiniTest.hpp"
#include "av/audio/Processors.hpp"

#include <cstdlib>
#include <new>
#include <vector>

// Real-time check: the processing path must not allocate on the heap.
//
// This file replaces the global operator new for the whole unit test binary. Allocations are
// only counted while the current thread has counting enabled, so the rest of the suite is
// unaffected.

namespace {
thread_local bool g_count_allocations = false;
thread_local std::size_t g_allocation_count = 0;
} // namespace

void* operator new(std::size_t size) {
    if (g_count_allocations) {
        ++g_allocation_count;
    }
    if (void* memory = std::malloc(size == 0 ? 1 : size)) {
        return memory;
    }
    throw std::bad_alloc{};
}

void operator delete(void* memory) noexcept {
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept {
    std::free(memory);
}

namespace {

// Starts counting allocations on this thread for the lifetime of the object.
class AllocationWindow {
public:
    AllocationWindow() {
        g_allocation_count = 0;
        g_count_allocations = true;
    }
    ~AllocationWindow() { g_count_allocations = false; }
    std::size_t count() const { return g_allocation_count; }
};

} // namespace

AV_TEST("ToneGenerator::process performs no heap allocation") {
    av::audio::ToneGenerator tone(440.0, 48000.0);
    std::vector<float> buffer(256 * 2); // allocated before the window opens

    std::size_t allocations = 0;
    {
        AllocationWindow window;
        for (int cycle = 0; cycle < 200; ++cycle) {
            tone.process(av::audio::AudioBufferView{buffer.data(), 2, 256},
                         av::audio::ConstAudioBufferView{}, av::audio::TransportInfo{});
        }
        allocations = window.count();
    }
    AV_CHECK_EQ(allocations, std::size_t{0});
}

AV_TEST("CaptureBuffer::process performs no heap allocation") {
    av::audio::CaptureBuffer capture(4096, 2);
    std::vector<float> input(256 * 2, 0.25f);

    std::size_t allocations = 0;
    {
        AllocationWindow window;
        for (int cycle = 0; cycle < 50; ++cycle) {
            capture.process(av::audio::AudioBufferView{},
                            av::audio::ConstAudioBufferView{input.data(), 2, 256},
                            av::audio::TransportInfo{});
        }
        allocations = window.count();
    }
    AV_CHECK_EQ(allocations, std::size_t{0});
}

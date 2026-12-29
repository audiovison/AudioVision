#include "MiniTest.hpp"
#include "av/arrange/Arrangement.hpp"
#include "av/arrange/ArrangementPlayer.hpp"
#include "av/audio/Processors.hpp"
#include "av/dsp/Biquad.hpp"
#include "av/dsp/DelayLine.hpp"
#include "av/dsp/Meter.hpp"
#include "av/fx/Effects.hpp"
#include "av/midi/MidiParser.hpp"
#include "av/midi/MidiScheduler.hpp"
#include "av/mixer/Mixer.hpp"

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

AV_TEST("Biquad and DelayLine processing performs no heap allocation") {
    av::dsp::Biquad filter;
    filter.set_lowpass(48000.0, 1000.0, 0.707);
    av::dsp::DelayLine delay(480);
    av::dsp::LevelMeter meter;
    std::vector<float> block(256, 0.1f); // allocated before the window opens

    std::size_t allocations = 0;
    {
        AllocationWindow window;
        for (int cycle = 0; cycle < 100; ++cycle) {
            for (float& sample : block) {
                sample = filter.process(sample);
                delay.push(sample);
                sample = delay.read(120);
            }
            meter.process(block.data(), block.size());
        }
        allocations = window.count();
    }
    AV_CHECK_EQ(allocations, std::size_t{0});
}

namespace {
struct NullSink final : av::midi::MidiEventSink {
    std::size_t count = 0;
    void on_midi(std::size_t, const av::midi::MidiMessage&) noexcept override { ++count; }
};
} // namespace

AV_TEST("MIDI parsing and scheduling perform no heap allocation on the audio path") {
    av::midi::MidiParser parser;
    av::midi::MidiEventScheduler scheduler(64);
    NullSink sink;
    const std::uint8_t wire[] = {0x90, 60, 100, 64, 90, 0x80, 60, 0};
    // Queue events before the window opens: pushing is control-thread work.
    for (std::uint64_t i = 0; i < 16; ++i) {
        (void)scheduler.push(i * 16, av::midi::note_on(0, 60, 100));
    }

    std::size_t allocations = 0;
    {
        AllocationWindow window;
        for (int i = 0; i < 100; ++i) {
            parser.feed_all(wire, sizeof(wire), [](const av::midi::MidiMessage&) {});
        }
        for (std::uint64_t block = 0; block < 4; ++block) {
            scheduler.process(block * 64, 64, sink);
        }
        allocations = window.count();
    }
    AV_CHECK_EQ(allocations, std::size_t{0});
}

AV_TEST("ArrangementPlayer::process performs no heap allocation") {
    using namespace av::arrange;
    using av::audio::AudioBufferView;
    using av::audio::ConstAudioBufferView;
    using av::audio::TransportInfo;
    auto created = Arrangement::create(48000, 120.0);
    AV_CHECK(created.ok());
    Arrangement arr = std::move(created).value();
    const TrackId a = arr.add_track("A").value();
    const TrackId b = arr.add_track("B").value();
    AudioAsset asset;
    asset.sample_rate = 48000;
    asset.channels = 2;
    asset.samples.assign(8192, 0.25f); // 4096 stereo frames
    const AssetId id = arr.add_asset(asset).value();
    AV_CHECK(arr.add_clip(a, id, 0, 0, 2048).ok());
    AV_CHECK(arr.add_clip(b, id, 512, 0, 4096, 0.5f).ok());

    ArrangementPlayer player;
    AV_CHECK(player.load(arr).ok()); // allocates here, on the control thread
    std::vector<float> buffer(256 * 2);

    AudioBufferView view{buffer.data(), 2, 256};
    ConstAudioBufferView none{};
    TransportInfo transport;
    transport.playing = true;
    {
        AllocationWindow window;
        for (std::uint64_t block = 0; block < 32; ++block) {
            transport.position_frames = block * 256;
            player.process(view, none, transport);
        }
        AV_CHECK_EQ(window.count(), std::size_t{0});
    }
}

AV_TEST("Mixer::process performs no heap allocation") {
    using av::audio::AudioBufferView;
    using av::audio::ConstAudioBufferView;
    using av::audio::TransportInfo;
    struct Invert final : av::mixer::Insert {
        void process(AudioBufferView stereo, const TransportInfo&) noexcept override {
            for (std::size_t i = 0; i < stereo.frames * stereo.channels; ++i) {
                stereo.data[i] = -stereo.data[i];
            }
        }
    };
    auto created = av::mixer::Mixer::create(48000, 2, 1, 256);
    AV_CHECK(created.ok());
    auto mixer = std::move(created).value();
    Invert insert;
    AV_CHECK(mixer->set_strip_insert(0, 0, &insert).ok());
    AV_CHECK(mixer->set_strip_group(1, 0).ok());
    AV_CHECK(mixer->set_strip_send(0, 0, 0.5f).ok());

    std::vector<float> a(256, 0.3f);
    std::vector<float> b(256, -0.2f);
    const ConstAudioBufferView inputs[2] = {ConstAudioBufferView{a.data(), 1, 256},
                                            ConstAudioBufferView{b.data(), 1, 256}};
    std::vector<float> out(512, 0.0f);
    TransportInfo transport;
    transport.playing = true;
    {
        AllocationWindow window;
        for (int block = 0; block < 32; ++block) {
            mixer->process(AudioBufferView{out.data(), 2, 256}, inputs, transport);
        }
        AV_CHECK_EQ(window.count(), std::size_t{0});
    }
}

AV_TEST("Built-in effects perform no heap allocation in process") {
    using av::audio::AudioBufferView;
    using av::audio::TransportInfo;
    av::fx::GainEffect gain(48000);
    av::fx::EqEffect eq(48000);
    av::fx::FilterEffect filter(48000);
    av::fx::DelayEffect delay(48000, 50.0f);
    AV_CHECK(gain.set_gain_db(-3.0f).ok());
    AV_CHECK(
        eq.set_band(0, av::fx::BandSettings{av::fx::BandType::Peak, 1000.0f, 1.0f, 6.0f}).ok());
    AV_CHECK(eq.set_band(1, av::fx::BandSettings{av::fx::BandType::HighShelf, 6000.0f, 0.7f, -4.0f})
                 .ok());
    AV_CHECK(filter.set_type(av::fx::FilterType::Lowpass).ok());
    AV_CHECK(filter.set_cutoff(4000.0f).ok());
    AV_CHECK(delay.set_time_ms(20.0f).ok());
    AV_CHECK(delay.set_feedback(0.4f).ok());

    std::vector<float> buffer(256 * 2, 0.25f);
    TransportInfo transport;
    transport.playing = true;
    // The first block configures the filters (allowed to allocate in that they do not; the test
    // checks the steady state after the parameters were applied).
    gain.process(AudioBufferView{buffer.data(), 2, 256}, transport);
    eq.process(AudioBufferView{buffer.data(), 2, 256}, transport);
    filter.process(AudioBufferView{buffer.data(), 2, 256}, transport);
    delay.process(AudioBufferView{buffer.data(), 2, 256}, transport);
    {
        AllocationWindow window;
        for (int block = 0; block < 32; ++block) {
            gain.process(AudioBufferView{buffer.data(), 2, 256}, transport);
            eq.process(AudioBufferView{buffer.data(), 2, 256}, transport);
            filter.process(AudioBufferView{buffer.data(), 2, 256}, transport);
            delay.process(AudioBufferView{buffer.data(), 2, 256}, transport);
        }
        AV_CHECK_EQ(window.count(), std::size_t{0});
    }
}

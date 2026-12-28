#include "MiniTest.hpp"
#include "av/audio/AudioEngine.hpp"
#include "av/audio/NullBackend.hpp"
#include "av/audio/Processors.hpp"

#include <atomic>
#include <chrono>
#include <memory>
#include <thread>
#include <utility>

using namespace std::chrono_literals;
using av::audio::AudioBufferView;
using av::audio::AudioDevice;
using av::audio::AudioEngine;
using av::audio::ConstAudioBufferView;
using av::audio::Direction;
using av::audio::EngineCommand;
using av::audio::StreamConfig;
using av::audio::TransportInfo;
using av::core::ErrorCode;

namespace {

std::unique_ptr<AudioDevice> open_null(Direction direction, StreamConfig config) {
    av::audio::NullBackend backend;
    auto device = backend.open(av::audio::NullBackend::kDeviceId, direction, config);
    if (!device.ok()) {
        return nullptr;
    }
    return std::move(device).value();
}

// Counts how often the engine calls it. Writes nothing.
class CountingProcessor final : public av::audio::AudioProcessor {
public:
    void process(AudioBufferView, ConstAudioBufferView, const TransportInfo&) noexcept override {
        calls.fetch_add(1, std::memory_order_relaxed);
    }
    std::atomic<std::size_t> calls{0};
};

const StreamConfig kPlayback{48000, 2, 256, av::audio::SampleFormat::Float32};

} // namespace

AV_TEST("AudioEngine refuses to start on a device that is not Float32") {
    auto device =
        open_null(Direction::Output, StreamConfig{48000, 2, 256, av::audio::SampleFormat::Int16});
    AV_CHECK(device != nullptr);
    if (device) {
        CountingProcessor processor;
        AudioEngine engine(std::move(device), Direction::Output, processor);
        const auto status = engine.start();
        AV_CHECK(!status.ok());
        AV_CHECK(status.error().code == ErrorCode::Unsupported);
        AV_CHECK(!engine.is_running());
    }
}

AV_TEST("AudioEngine renders cycles and counts delivered frames") {
    auto device = open_null(Direction::Output, kPlayback);
    AV_CHECK(device != nullptr);
    if (device) {
        av::audio::ToneGenerator tone(440.0, 48000.0);
        AudioEngine engine(std::move(device), Direction::Output, tone);
        AV_CHECK(engine.start().ok());
        const bool delivered =
            avtest::wait_until([&] { return engine.stats().frames_delivered >= 4800; }, 5000ms);
        engine.stop();

        const auto stats = engine.stats();
        AV_CHECK(delivered);
        AV_CHECK(stats.cycles > 0);
        AV_CHECK(!stats.failed);
        AV_CHECK_EQ(stats.xruns, std::uint64_t{0});
        AV_CHECK(!engine.is_running());
    }
}

AV_TEST("A stopped transport renders silence and does not advance") {
    auto device = open_null(Direction::Output, kPlayback);
    AV_CHECK(device != nullptr);
    if (device) {
        CountingProcessor processor;
        AudioEngine engine(std::move(device), Direction::Output, processor);
        AV_CHECK(engine.start().ok());

        std::this_thread::sleep_for(20ms);
        AV_CHECK_EQ(processor.calls.load(), std::size_t{0});
        AV_CHECK_EQ(engine.transport().position_frames, std::uint64_t{0});

        AV_CHECK(engine.send(EngineCommand::Play).ok());
        AV_CHECK(
            avtest::wait_until([&] { return engine.transport().position_frames >= 4800; }, 5000ms));

        AV_CHECK(engine.send(EngineCommand::Stop).ok());
        std::this_thread::sleep_for(20ms);
        const std::uint64_t stopped_at = engine.transport().position_frames;
        std::this_thread::sleep_for(30ms);
        AV_CHECK_EQ(engine.transport().position_frames, stopped_at);
        AV_CHECK(!engine.transport().playing);

        engine.stop();
        AV_CHECK(processor.calls.load() > 0);
    }
}

AV_TEST("Rewind sets the transport position back to zero") {
    auto device = open_null(Direction::Output, kPlayback);
    AV_CHECK(device != nullptr);
    if (device) {
        CountingProcessor processor;
        AudioEngine engine(std::move(device), Direction::Output, processor);
        AV_CHECK(engine.start().ok());
        AV_CHECK(engine.send(EngineCommand::Play).ok());
        AV_CHECK(
            avtest::wait_until([&] { return engine.transport().position_frames >= 2400; }, 5000ms));

        AV_CHECK(engine.send(EngineCommand::Stop).ok());
        AV_CHECK(engine.send(EngineCommand::Rewind).ok());
        AV_CHECK(
            avtest::wait_until([&] { return engine.transport().position_frames == 0; }, 5000ms));
        AV_CHECK(!engine.transport().playing);
        engine.stop();
    }
}

AV_TEST("The command queue reports ResourceExhausted when full") {
    av::audio::ToneGenerator tone(440.0, 48000.0);
    AudioEngine engine(nullptr, Direction::Output, tone, 2);
    AV_CHECK(engine.send(EngineCommand::Play).ok());
    AV_CHECK(engine.send(EngineCommand::Stop).ok());
    const auto full = engine.send(EngineCommand::Rewind);
    AV_CHECK(!full.ok());
    AV_CHECK(full.error().code == ErrorCode::ResourceExhausted);
}

AV_TEST("AudioEngine rejects a second start and tolerates repeated stop") {
    auto device = open_null(Direction::Output, kPlayback);
    AV_CHECK(device != nullptr);
    if (device) {
        av::audio::ToneGenerator tone(440.0, 48000.0);
        AudioEngine engine(std::move(device), Direction::Output, tone);
        AV_CHECK(engine.start().ok());
        const auto again = engine.start();
        AV_CHECK(!again.ok());
        AV_CHECK(again.error().code == ErrorCode::InvalidState);
        engine.stop();
        engine.stop();
        AV_CHECK(!engine.is_running());
    }
}

AV_TEST("AudioEngine without a device cannot start") {
    av::audio::ToneGenerator tone(440.0, 48000.0);
    AudioEngine engine(nullptr, Direction::Output, tone);
    const auto status = engine.start();
    AV_CHECK(!status.ok());
    AV_CHECK(status.error().code == ErrorCode::InvalidState);
}

AV_TEST("Capture records frames from the input device once playing") {
    auto device =
        open_null(Direction::Input, StreamConfig{48000, 2, 256, av::audio::SampleFormat::Float32});
    AV_CHECK(device != nullptr);
    if (device) {
        av::audio::CaptureBuffer capture(48000, 2);
        AudioEngine engine(std::move(device), Direction::Input, capture);
        AV_CHECK(engine.start().ok());
        AV_CHECK(engine.send(EngineCommand::Play).ok());
        const bool recorded =
            avtest::wait_until([&] { return capture.frames_recorded() >= 4800; }, 5000ms);
        engine.stop();

        AV_CHECK(recorded);
        bool silent = true;
        for (std::size_t i = 0; i < capture.frames_recorded() * 2; ++i) {
            silent = silent && capture.data()[i] == 0.0f;
        }
        AV_CHECK(silent); // the null input device is silence
    }
}

#pragma once

#include "av/audio/AudioBackend.hpp"
#include "av/audio/AudioProcessor.hpp"
#include "av/core/Memory.hpp"
#include "av/core/Result.hpp"
#include "av/core/SpscQueue.hpp"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>

namespace av::audio {

// Commands from the control thread to the audio thread.
enum class EngineCommand : std::uint8_t {
    Play,   // start advancing the transport and calling the processor
    Stop,   // stop the transport; output is silence
    Rewind, // set the position back to zero
};

struct EngineStats {
    std::uint64_t cycles = 0;           // callback cycles run
    std::uint64_t frames_delivered = 0; // frames written to (or read from) the device
    std::uint64_t xruns = 0;            // underruns or overruns recovered
    std::uint64_t max_cycle_ns = 0;     // longest cycle, including device I/O
    bool failed = false;                // the device failed and the engine stopped itself
};

// Real-time audio engine (alpha).
//
// One thread runs the callback loop: apply pending commands, render or capture one period, then
// transfer it to the device. The control thread starts and stops the engine, sends commands and
// reads statistics. Nothing on the control thread touches the device while the engine runs.
//
// The engine processes Float32 samples. start() rejects other negotiated formats.
// Threading: start(), stop() and the accessors are control-thread operations. send() may be
// called from several control threads (it is serialised internally).
class AudioEngine {
public:
    // The engine takes ownership of `device`. `processor` must outlive the engine.
    AudioEngine(std::unique_ptr<AudioDevice> device, Direction direction, AudioProcessor& processor,
                std::size_t command_capacity = 64);
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;
    ~AudioEngine();

    // Allocates the cycle buffers and starts the audio thread.
    [[nodiscard]] av::core::Status start();
    // Stops the audio thread and waits for it. Idempotent.
    void stop() noexcept;

    [[nodiscard]] bool is_running() const noexcept {
        return running_.load(std::memory_order_acquire);
    }

    // Queues a command. Returns ResourceExhausted when the queue is full. Commands are accepted
    // before start() and are applied at the next cycle.
    [[nodiscard]] av::core::Status send(EngineCommand command);

    // Snapshot of the transport. Position and playing flag are read separately, so they can be
    // one cycle apart while the engine runs.
    [[nodiscard]] TransportInfo transport() const noexcept;
    [[nodiscard]] EngineStats stats() const noexcept;

private:
    void audio_thread_main() noexcept;
    void apply_commands() noexcept;
    [[nodiscard]] bool run_output_cycle() noexcept;
    [[nodiscard]] bool run_input_cycle() noexcept;

    std::unique_ptr<AudioDevice> device_;
    Direction direction_;
    AudioProcessor& processor_;
    av::core::SpscQueue<EngineCommand> commands_;
    std::mutex send_mutex_;

    av::core::AlignedBuffer<float> output_;
    av::core::AlignedBuffer<float> input_;
    std::size_t channels_ = 0;
    std::size_t frames_per_cycle_ = 0;

    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> stop_requested_{false};
    std::atomic<bool> playing_{false};
    std::atomic<bool> failed_{false};
    std::atomic<std::uint64_t> position_{0};
    std::atomic<std::uint64_t> cycles_{0};
    std::atomic<std::uint64_t> frames_delivered_{0};
    std::atomic<std::uint64_t> xruns_{0};
    std::atomic<std::uint64_t> max_cycle_ns_{0};
};

} // namespace av::audio

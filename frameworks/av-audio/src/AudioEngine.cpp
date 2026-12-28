#include "av/audio/AudioEngine.hpp"

#include "av/core/Stopwatch.hpp"
#include "av/core/Threading.hpp"

#include <algorithm>
#include <new>
#include <string>
#include <system_error>
#include <utility>

namespace av::audio {

namespace {

// A device that makes no progress for this many consecutive calls is considered hung.
constexpr std::size_t kMaxStalledCalls = 1000;

} // namespace

AudioEngine::AudioEngine(std::unique_ptr<AudioDevice> device, Direction direction,
                         AudioProcessor& processor, std::size_t command_capacity)
    : device_(std::move(device)), direction_(direction), processor_(processor),
      commands_(command_capacity) {}

AudioEngine::~AudioEngine() {
    stop();
}

av::core::Status AudioEngine::start() {
    using av::core::Error;
    using av::core::ErrorCode;

    if (running_.load(std::memory_order_acquire)) {
        return Error{ErrorCode::InvalidState, "the engine is already running"};
    }
    // A previous audio thread may have ended after a device failure. Join it before reuse.
    if (thread_.joinable()) {
        thread_.join();
    }
    if (!device_ || !device_->is_open()) {
        return Error{ErrorCode::InvalidState, "the audio device is not open"};
    }

    const StreamConfig config = device_->config();
    if (config.format != SampleFormat::Float32) {
        return Error{ErrorCode::Unsupported,
                     "the engine processes Float32 samples; the device negotiated " +
                         std::string(to_string(config.format))};
    }

    // All real-time buffers are allocated here, on the control thread, and never again.
    const std::size_t samples = std::size_t{config.buffer_frames} * config.channels;
    try {
        output_ = av::core::AlignedBuffer<float>(samples);
        input_ = av::core::AlignedBuffer<float>(samples);
    } catch (const std::bad_alloc&) {
        return Error{ErrorCode::ResourceExhausted, "cannot allocate engine buffers"};
    }
    channels_ = config.channels;
    frames_per_cycle_ = config.buffer_frames;

    stop_requested_.store(false, std::memory_order_release);
    failed_.store(false, std::memory_order_release);
    cycles_.store(0, std::memory_order_release);
    frames_delivered_.store(0, std::memory_order_release);
    xruns_.store(0, std::memory_order_release);
    max_cycle_ns_.store(0, std::memory_order_release);

    running_.store(true, std::memory_order_release);
    try {
        thread_ = std::thread([this] { audio_thread_main(); });
    } catch (const std::system_error& error) {
        running_.store(false, std::memory_order_release);
        return Error{ErrorCode::ResourceExhausted,
                     std::string("cannot start the audio thread: ") + error.what()};
    }
    return std::monostate{};
}

void AudioEngine::stop() noexcept {
    stop_requested_.store(true, std::memory_order_release);
    if (thread_.joinable()) {
        thread_.join();
    }
    running_.store(false, std::memory_order_release);
}

av::core::Status AudioEngine::send(EngineCommand command) {
    std::lock_guard lock(send_mutex_);
    if (!commands_.try_push(command)) {
        return av::core::Error{av::core::ErrorCode::ResourceExhausted,
                               "the engine command queue is full"};
    }
    return std::monostate{};
}

TransportInfo AudioEngine::transport() const noexcept {
    TransportInfo info;
    info.position_frames = position_.load(std::memory_order_acquire);
    info.playing = playing_.load(std::memory_order_acquire);
    return info;
}

EngineStats AudioEngine::stats() const noexcept {
    EngineStats snapshot;
    snapshot.cycles = cycles_.load(std::memory_order_acquire);
    snapshot.frames_delivered = frames_delivered_.load(std::memory_order_acquire);
    snapshot.xruns = xruns_.load(std::memory_order_acquire);
    snapshot.max_cycle_ns = max_cycle_ns_.load(std::memory_order_acquire);
    snapshot.failed = failed_.load(std::memory_order_acquire);
    return snapshot;
}

void AudioEngine::audio_thread_main() noexcept {
    (void)av::core::set_current_thread_name("av-audio");

    while (!stop_requested_.load(std::memory_order_acquire)) {
        apply_commands();

        av::core::Stopwatch watch;
        const bool ok = direction_ == Direction::Output ? run_output_cycle() : run_input_cycle();
        const auto elapsed = static_cast<std::uint64_t>(watch.elapsed_ns());

        cycles_.fetch_add(1, std::memory_order_relaxed);
        if (elapsed > max_cycle_ns_.load(std::memory_order_relaxed)) {
            max_cycle_ns_.store(elapsed, std::memory_order_relaxed);
        }
        if (!ok) {
            failed_.store(true, std::memory_order_release);
            break;
        }
    }
    running_.store(false, std::memory_order_release);
}

void AudioEngine::apply_commands() noexcept {
    EngineCommand command{};
    while (commands_.try_pop(command)) {
        switch (command) {
        case EngineCommand::Play:
            playing_.store(true, std::memory_order_release);
            break;
        case EngineCommand::Stop:
            playing_.store(false, std::memory_order_release);
            break;
        case EngineCommand::Rewind:
            // Only the audio thread writes the position, so this cannot race with the cycle.
            position_.store(0, std::memory_order_release);
            break;
        }
    }
}

bool AudioEngine::run_output_cycle() noexcept {
    const std::size_t channels = channels_;
    const std::size_t frames = frames_per_cycle_;
    float* samples = output_.data();
    const std::uint64_t position = position_.load(std::memory_order_acquire);
    const bool playing = playing_.load(std::memory_order_acquire);

    if (playing) {
        processor_.process(AudioBufferView{samples, channels, frames}, ConstAudioBufferView{},
                           TransportInfo{position, true});
    } else {
        std::fill_n(samples, frames * channels, 0.0f);
    }

    std::size_t done = 0;
    std::size_t stalls = 0;
    while (done < frames) {
        const IoResult result =
            device_->write_interleaved(samples + done * channels, frames - done);
        if (result.failed) {
            return false;
        }
        if (result.xrun) {
            xruns_.fetch_add(1, std::memory_order_relaxed);
        }
        if (result.frames == 0) {
            if (++stalls > kMaxStalledCalls) {
                return false;
            }
            continue;
        }
        stalls = 0;
        done += std::min(result.frames, frames - done);
    }

    frames_delivered_.fetch_add(frames, std::memory_order_relaxed);
    if (playing) {
        position_.store(position + frames, std::memory_order_release);
    }
    return true;
}

bool AudioEngine::run_input_cycle() noexcept {
    const std::size_t channels = channels_;
    const std::size_t frames = frames_per_cycle_;
    float* samples = input_.data();
    const std::uint64_t position = position_.load(std::memory_order_acquire);
    const bool playing = playing_.load(std::memory_order_acquire);

    std::size_t done = 0;
    std::size_t stalls = 0;
    while (done < frames) {
        const IoResult result = device_->read_interleaved(samples + done * channels, frames - done);
        if (result.failed) {
            return false;
        }
        if (result.xrun) {
            xruns_.fetch_add(1, std::memory_order_relaxed);
        }
        if (result.frames == 0) {
            if (++stalls > kMaxStalledCalls) {
                return false;
            }
            continue;
        }
        stalls = 0;
        done += std::min(result.frames, frames - done);
    }

    if (playing) {
        processor_.process(AudioBufferView{}, ConstAudioBufferView{samples, channels, frames},
                           TransportInfo{position, true});
        position_.store(position + frames, std::memory_order_release);
    }
    frames_delivered_.fetch_add(frames, std::memory_order_relaxed);
    return true;
}

} // namespace av::audio

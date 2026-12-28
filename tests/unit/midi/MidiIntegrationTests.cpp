#include "MiniTest.hpp"
#include "av/audio/AudioProcessor.hpp"
#include "av/dsp/SmoothedValue.hpp"
#include "av/midi/MidiParser.hpp"
#include "av/midi/MidiScheduler.hpp"

#include <vector>

using namespace av::midi;

namespace {

// A voice gate written against M03 (AudioProcessor) and M04 (SmoothedValue).
// Note on opens the gate, note off closes it. The gain ramps, so no click.
class GateVoice final : public av::audio::AudioProcessor, public MidiEventSink {
public:
    GateVoice() : gain_(0.0f, 64) {}

    // Clears the per-block event record. Call before each scheduler.process().
    void reset_block() noexcept {
        has_on_ = false;
        has_off_ = false;
    }

    void on_midi(std::size_t frame_offset, const MidiMessage& message) noexcept override {
        // The block-level renderer below applies events at their offset. Record them for it.
        if (message.is_note_on()) {
            pending_on_ = frame_offset;
            has_on_ = true;
        } else if (message.is_note_off()) {
            pending_off_ = frame_offset;
            has_off_ = true;
        }
    }

    void process(av::audio::AudioBufferView output, av::audio::ConstAudioBufferView,
                 const av::audio::TransportInfo&) noexcept override {
        for (std::size_t frame = 0; frame < output.frames; ++frame) {
            if (has_on_ && frame == pending_on_) {
                gain_.set_target(1.0f);
                has_on_ = false;
            }
            if (has_off_ && frame == pending_off_) {
                gain_.set_target(0.0f);
                has_off_ = false;
            }
            const float g = gain_.next();
            for (std::size_t c = 0; c < output.channels; ++c) {
                output.data[frame * output.channels + c] = g;
            }
        }
    }

private:
    av::dsp::SmoothedValue gain_;
    std::size_t pending_on_ = 0;
    std::size_t pending_off_ = 0;
    bool has_on_ = false;
    bool has_off_ = false;
};

// Renders `total` frames in blocks of `block` and returns the gain of every frame.
std::vector<float> render(MidiEventScheduler& scheduler, GateVoice& voice, std::size_t total,
                          std::size_t block) {
    std::vector<float> out;
    std::vector<float> buffer(block);
    for (std::uint64_t start = 0; start < total; start += block) {
        voice.reset_block();
        scheduler.process(start, block, voice);
        voice.process(av::audio::AudioBufferView{buffer.data(), 1, block},
                      av::audio::ConstAudioBufferView{}, av::audio::TransportInfo{start, true});
        out.insert(out.end(), buffer.begin(), buffer.end());
    }
    return out;
}

} // namespace

AV_TEST("MIDI events open and close a DSP gate at the exact sample, across block boundaries") {
    // Note on at frame 100 and note off at frame 300, rendered in 64-frame blocks that do not line
    // up.
    MidiEventScheduler scheduler;
    AV_CHECK(scheduler.push(100, note_on(0, 60, 100)).ok());
    AV_CHECK(scheduler.push(300, note_off(0, 60)).ok());

    GateVoice voice;
    const std::vector<float> gain = render(scheduler, voice, 512, 64);

    AV_CHECK_EQ(gain.size(), std::size_t{512});
    AV_CHECK(gain[99] == 0.0f);      // silent before the note
    AV_CHECK(gain[100] > 0.0f);      // ramp starts at the note-on frame
    AV_CHECK(gain[101] > gain[100]); // rising ramp, not a jump
    AV_CHECK(gain[200] > 0.99f);     // open
    AV_CHECK(gain[300] < gain[299]); // falling after note off
    AV_CHECK(gain[400] == 0.0f);     // closed and settled
    AV_CHECK_EQ(scheduler.delivered_events(), std::uint64_t{2});
    AV_CHECK_EQ(scheduler.late_events(), std::uint64_t{0});
}

AV_TEST("Parsed MIDI bytes drive the scheduler end to end") {
    // Wire bytes: note on at byte-stream position, parsed then scheduled at frame 128.
    const std::uint8_t wire[] = {0x90, 67, 110};
    MidiParser parser;
    MidiEventScheduler scheduler;
    parser.feed_all(wire, sizeof(wire),
                    [&](const MidiMessage& m) { AV_CHECK(scheduler.push(128, m).ok()); });

    GateVoice voice;
    const std::vector<float> gain = render(scheduler, voice, 256, 64);
    AV_CHECK(gain[127] == 0.0f);
    AV_CHECK(gain[128] > 0.0f);
}

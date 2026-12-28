#include "MiniTest.hpp"
#include "av/mixer/Mixer.hpp"

#include <array>
#include <cmath>
#include <memory>
#include <vector>

using namespace av::mixer;
using av::audio::AudioBufferView;
using av::audio::ConstAudioBufferView;
using av::audio::TransportInfo;
using av::core::ErrorCode;

namespace {

constexpr std::uint32_t kRate = 48000;
constexpr std::size_t kFrames = 480;
const float kCentre = static_cast<float>(std::sqrt(0.5)); // constant-power centre, -3 dB

struct Scale final : Insert {
    float factor = 0.5f;
    void process(AudioBufferView stereo, const TransportInfo&) noexcept override {
        for (std::size_t i = 0; i < stereo.frames * stereo.channels; ++i) {
            stereo.data[i] *= factor;
        }
    }
};

std::unique_ptr<Mixer> make_mixer(std::size_t strips, std::size_t groups = 2) {
    auto created = Mixer::create(kRate, strips, groups, 1024);
    AV_CHECK(created.ok());
    return std::move(created).value();
}

// Renders one block. `inputs` holds one buffer per strip. `frames` frames are rendered from
// `output`.
void render(Mixer& mixer, std::vector<float>& out, const std::vector<std::vector<float>>& inputs,
            const std::vector<std::size_t>& channels, std::size_t frames = kFrames) {
    std::vector<ConstAudioBufferView> views;
    for (std::size_t s = 0; s < inputs.size(); ++s) {
        views.push_back(ConstAudioBufferView{inputs[s].data(), channels[s], frames});
    }
    out.assign(frames * 2, 7.0f); // garbage: the mixer must overwrite it
    AudioBufferView view{out.data(), 2, frames};
    TransportInfo transport;
    transport.playing = true;
    mixer.process(view, views, transport);
}

// Runs a silent block first so the smoothed gains and pan reach their targets.
void warm_up(Mixer& mixer, std::size_t strips, std::size_t channels = 1) {
    std::vector<std::vector<float>> silence(strips, std::vector<float>(1024 * channels, 0.0f));
    std::vector<std::size_t> ch(strips, channels);
    std::vector<float> out;
    render(mixer, out, silence, ch, 1024);
}

} // namespace

AV_TEST("Pan laws: constant power at centre, balance for stereo") {
    const PanGains centre = constant_power_pan(0.0f);
    AV_CHECK(std::fabs(centre.left - kCentre) < 1e-6f);
    AV_CHECK(std::fabs(centre.right - kCentre) < 1e-6f);
    for (float pan = -1.0f; pan <= 1.0f; pan += 0.25f) {
        const PanGains g = constant_power_pan(pan);
        AV_CHECK(std::fabs(g.left * g.left + g.right * g.right - 1.0f) < 1e-5f);
    }
    const PanGains hard_left = constant_power_pan(-1.0f);
    AV_CHECK(std::fabs(hard_left.left - 1.0f) < 1e-6f);
    AV_CHECK(std::fabs(hard_left.right) < 1e-6f);

    const PanGains bal = stereo_balance(0.5f);
    AV_CHECK(bal.left == 0.5f);
    AV_CHECK(bal.right == 1.0f);
    AV_CHECK(stereo_balance(0.0f).left == 1.0f);
    AV_CHECK(stereo_balance(0.0f).right == 1.0f);
}

AV_TEST("Mixer.create validates its arguments") {
    AV_CHECK(Mixer::create(kRate, 4, 2, 512).ok());
    AV_CHECK(Mixer::create(kRate, 4, 0, 512).ok());
    AV_CHECK(Mixer::create(kRate, 0, 2, 512).error().code == ErrorCode::OutOfRange);
    AV_CHECK(!Mixer::create(kRate, kMaxStrips + 1, 2, 512).ok());
    AV_CHECK(!Mixer::create(kRate, 4, kMaxGroups + 1, 512).ok());
    AV_CHECK(!Mixer::create(kRate, 4, 2, 0).ok());
    AV_CHECK(!Mixer::create(7999, 4, 2, 512).ok());
}

AV_TEST("Setters reject out-of-range indices and values") {
    auto mixer = make_mixer(2, 1);
    AV_CHECK(!mixer->set_strip_gain(2, 1.0f).ok());
    AV_CHECK(!mixer->set_strip_gain(0, kMaxLevel + 0.1f).ok());
    AV_CHECK(!mixer->set_strip_gain(0, -0.1f).ok());
    AV_CHECK(!mixer->set_strip_pan(0, 1.5f).ok());
    AV_CHECK(!mixer->set_strip_send(0, kAuxBuses, 0.5f).ok());
    AV_CHECK(!mixer->set_strip_group(0, 1).ok()); // only group 0 exists
    AV_CHECK(!mixer->set_strip_group(0, -2).ok());
    AV_CHECK(mixer->set_strip_group(0, -1).ok()); // master
    AV_CHECK(mixer->set_strip_group(0, 0).ok());
    AV_CHECK(!mixer->set_strip_insert(0, kInsertSlots, nullptr).ok());
    AV_CHECK(!mixer->set_group_gain(1, 1.0f).ok());
    AV_CHECK(!mixer->set_aux_gain(kAuxBuses, 1.0f).ok());
    AV_CHECK(mixer->set_master_gain(0.5f).ok());
    AV_CHECK(mixer->master_gain() == 0.5f);
}

AV_TEST("A mono strip at centre pan is -3 dB on each side") {
    auto mixer = make_mixer(1, 0);
    warm_up(*mixer, 1);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    for (std::size_t f = 0; f < kFrames; ++f) {
        AV_CHECK(std::fabs(out[2 * f] - kCentre) < 1e-5f);
        AV_CHECK(std::fabs(out[2 * f + 1] - kCentre) < 1e-5f);
    }
}

AV_TEST("A stereo strip panned hard left drops the right channel") {
    auto mixer = make_mixer(1, 0);
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    warm_up(*mixer, 1, 2);
    std::vector<float> stereo(kFrames * 2);
    for (std::size_t f = 0; f < kFrames; ++f) {
        stereo[2 * f] = 0.5f;
        stereo[2 * f + 1] = 0.25f;
    }
    std::vector<float> out;
    render(*mixer, out, {stereo}, {2});
    AV_CHECK(std::fabs(out[2 * 100] - 0.5f) < 1e-5f);
    AV_CHECK(std::fabs(out[2 * 100 + 1]) < 1e-6f);
}

AV_TEST("Mute silences a strip; solo keeps only soloed strips") {
    auto mixer = make_mixer(2, 0);
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    AV_CHECK(mixer->set_strip_pan(1, -1.0f).ok());
    warm_up(*mixer, 2);
    const std::vector<std::vector<float>> inputs = {std::vector<float>(kFrames, 1.0f),
                                                    std::vector<float>(kFrames, 0.5f)};
    std::vector<float> out;

    AV_CHECK(mixer->set_strip_mute(0, true).ok());
    render(*mixer, out, inputs, {1, 1});
    AV_CHECK(std::fabs(out[0] - 0.5f) < 1e-5f); // only strip 1 is heard

    AV_CHECK(mixer->set_strip_mute(0, false).ok());
    AV_CHECK(mixer->set_strip_solo(1, true).ok());
    render(*mixer, out, inputs, {1, 1});
    AV_CHECK(std::fabs(out[0] - 0.5f) < 1e-5f);

    // A muted strip is silent even when it is soloed.
    AV_CHECK(mixer->set_strip_mute(1, true).ok());
    render(*mixer, out, inputs, {1, 1});
    AV_CHECK(out[0] == 0.0f);
}

AV_TEST("Group routing: group gain applies, group mute silences") {
    auto mixer = make_mixer(1, 1);
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    AV_CHECK(mixer->set_strip_group(0, 0).ok());
    AV_CHECK(mixer->set_group_gain(0, 0.5f).ok());
    warm_up(*mixer, 1);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(std::fabs(out[0] - 0.5f) < 1e-5f);

    AV_CHECK(mixer->set_group_mute(0, true).ok());
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(out[0] == 0.0f);
}

AV_TEST("Sends are post-fader and feed the aux return") {
    auto mixer = make_mixer(1, 0);
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    AV_CHECK(mixer->set_strip_gain(0, 0.5f).ok());
    AV_CHECK(mixer->set_strip_send(0, 0, 1.0f).ok());
    AV_CHECK(mixer->set_aux_gain(0, 0.5f).ok());
    warm_up(*mixer, 1);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    // Direct: 1 * 0.5 (fader). Return: 0.5 (fader) * 1 (send) * 0.5 (aux) = 0.25. Total 0.75.
    AV_CHECK(std::fabs(out[0] - 0.75f) < 1e-5f);

    AV_CHECK(mixer->set_aux_mute(0, true).ok());
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(std::fabs(out[0] - 0.5f) < 1e-5f);
}

AV_TEST("Inserts run pre-fader, in place, on the stereo signal") {
    auto mixer = make_mixer(1, 0);
    Scale scale;
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    AV_CHECK(mixer->set_strip_gain(0, 0.5f).ok());
    AV_CHECK(mixer->set_strip_insert(0, 0, &scale).ok());
    warm_up(*mixer, 1);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(std::fabs(out[0] - 0.25f) < 1e-5f); // insert 0.5 * fader 0.5

    AV_CHECK(mixer->set_strip_insert(0, 0, nullptr).ok());
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(std::fabs(out[0] - 0.5f) < 1e-5f);
}

AV_TEST("Master gain and mute") {
    auto mixer = make_mixer(1, 0);
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    AV_CHECK(mixer->set_master_gain(0.5f).ok());
    warm_up(*mixer, 1);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(std::fabs(out[0] - 0.5f) < 1e-5f);

    AV_CHECK(mixer->set_master_mute(true).ok());
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(out[0] == 0.0f);
}

AV_TEST("Gain changes ramp instead of stepping") {
    auto mixer = make_mixer(1, 0);
    AV_CHECK(mixer->set_strip_pan(0, -1.0f).ok());
    warm_up(*mixer, 1);
    AV_CHECK(mixer->set_strip_gain(0, 0.0f).ok());
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(out[0] > 0.9f);                  // starts near the old gain of 1
    AV_CHECK(out[2 * (kFrames - 1)] < 0.01f); // ends at the new gain of 0
    AV_CHECK(out[2 * 100] < out[2 * 10]);     // falls monotonically
}

AV_TEST("Meters report the post-fader peak of the last block") {
    auto mixer = make_mixer(1, 0);
    warm_up(*mixer, 1);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    AV_CHECK(std::fabs(mixer->strip_peak(0) - kCentre) < 1e-5f);
    AV_CHECK(std::fabs(mixer->master_peak() - kCentre) < 1e-5f);

    // Silence: the held peak decays (0.9999 per sample) rather than snapping to zero.
    render(*mixer, out, {std::vector<float>(kFrames, 0.0f)}, {1});
    AV_CHECK(mixer->strip_peak(0) < kCentre);
    AV_CHECK(mixer->strip_peak(0) > 0.0f);
}

AV_TEST("Missing inputs are silent and a non-stereo output is cleared") {
    auto mixer = make_mixer(2, 0);
    warm_up(*mixer, 2);
    std::vector<float> out;
    render(*mixer, out, {std::vector<float>(kFrames, 1.0f)}, {1});
    // Strip 1 has no input in the span below, so only strip 0 contributes.
    std::vector<ConstAudioBufferView> views{ConstAudioBufferView{}, ConstAudioBufferView{}};
    std::vector<float> garbage(kFrames, 3.0f);
    AudioBufferView mono{garbage.data(), 1, kFrames};
    mixer->process(mono, views, TransportInfo{});
    for (const float s : garbage) {
        AV_CHECK(s == 0.0f);
    }
}

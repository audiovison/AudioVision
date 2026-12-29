#include "MiniTest.hpp"
#include "av/mixer/Mixer.hpp"
#include "av/mixer/MixerView.hpp"
#include "av/ui/Ui.hpp"

#include <cmath>
#include <vector>

using namespace av::mixer;
using av::audio::AudioBufferView;
using av::audio::ConstAudioBufferView;
using av::audio::TransportInfo;
using av::ui::PointerAction;
using av::ui::PointerEvent;

namespace {

// Column i of the view is root child i; inside a strip column: 0 label, 1 pan, 2 fader, 3 mute, 4
// solo, 5 meter. The master column is the last root child: 0 label, 1 fader, 2 mute, 3 meter.
av::ui::Widget& child(av::ui::Widget& w, std::size_t i) {
    return *w.children()[i];
}

// Clicks a point that is `fraction` of the way across a horizontal slider.
void drag_slider(av::ui::Ui& ui, av::ui::Widget& slider, float fraction) {
    const float x = slider.bounds.x + fraction * slider.bounds.width;
    const float y = slider.bounds.y + slider.bounds.height / 2.0f;
    AV_CHECK(ui.dispatch(PointerEvent{PointerAction::Down, av::ui::Point{x, y}}));
    AV_CHECK(ui.dispatch(PointerEvent{PointerAction::Up, av::ui::Point{x, y}}));
}

// Drags a vertical fader: `fraction` of the way up from the bottom edge.
void drag_fader(av::ui::Ui& ui, av::ui::Widget& fader, float fraction) {
    const float x = fader.bounds.x + fader.bounds.width / 2.0f;
    const float y = fader.bounds.bottom() - fraction * fader.bounds.height;
    AV_CHECK(ui.dispatch(PointerEvent{PointerAction::Down, av::ui::Point{x, y}}));
    AV_CHECK(ui.dispatch(PointerEvent{PointerAction::Up, av::ui::Point{x, y}}));
}

void click(av::ui::Ui& ui, av::ui::Widget& widget) {
    const av::ui::Point p{widget.bounds.x + widget.bounds.width / 2.0f,
                          widget.bounds.y + widget.bounds.height / 2.0f};
    AV_CHECK(ui.dispatch(PointerEvent{PointerAction::Down, p}));
    AV_CHECK(ui.dispatch(PointerEvent{PointerAction::Up, p}));
}

} // namespace

AV_TEST("Fader mapping round-trips and unity sits at about 0.707") {
    AV_CHECK(std::fabs(fader_to_gain(1.0f) - 2.0f) < 1e-6f);
    AV_CHECK(std::fabs(fader_to_gain(0.0f)) < 1e-9f);
    AV_CHECK(std::fabs(gain_to_fader(1.0f) - std::sqrt(0.5f)) < 1e-6f);
    for (float g = 0.0f; g <= 2.0f; g += 0.25f) {
        AV_CHECK(std::fabs(fader_to_gain(gain_to_fader(g)) - g) < 1e-5f);
    }
}

AV_TEST("MixerView builds one column per strip plus master, and renders") {
    auto created = Mixer::create(48000, 3, 1, 256);
    AV_CHECK(created.ok());
    auto mixer = std::move(created).value();
    av::ui::Ui ui(420.0f, 340.0f);
    MixerView view(ui, *mixer, {"Drums", "Bass"});
    AV_CHECK_EQ(ui.root().children().size(), std::size_t{4}); // 3 strips + master

    av::ui::Canvas canvas(420, 340);
    ui.render(canvas, av::ui::Theme{});
    // Columns must sit inside the canvas and not overlap.
    for (std::size_t i = 0; i + 1 < ui.root().children().size(); ++i) {
        const auto& a = ui.root().children()[i]->bounds;
        const auto& b = ui.root().children()[i + 1]->bounds;
        AV_CHECK(a.right() <= b.x);
    }
    AV_CHECK(ui.root().children().back()->bounds.right() <= 420.0f);
}

AV_TEST("Dragging a fader and clicking mute and solo change the mixer") {
    auto created = Mixer::create(48000, 2, 0, 256);
    AV_CHECK(created.ok());
    auto mixer = std::move(created).value();
    av::ui::Ui ui(420.0f, 340.0f);
    MixerView view(ui, *mixer, {"A", "B"});
    auto& strip = child(ui.root(), 1);

    // Bounds are half-open, so aim just inside the top edge. 2 * 0.99^2 is about 1.96.
    drag_fader(ui, child(strip, 2), 0.99f);
    AV_CHECK(mixer->strip_gain(1) > 1.9f);
    AV_CHECK(mixer->strip_gain(1) <= 2.0f);

    click(ui, child(strip, 3));
    AV_CHECK(mixer->strip_muted(1));
    click(ui, child(strip, 4));
    AV_CHECK(mixer->strip_soloed(1));
    AV_CHECK(!mixer->strip_muted(0));

    drag_slider(ui, child(strip, 1), 0.0f); // hard left
    AV_CHECK(std::fabs(mixer->strip_pan(1) + 1.0f) < 1e-5f);

    // Changing the mixer elsewhere and re-syncing updates the widgets.
    AV_CHECK(mixer->set_strip_mute(0, true).ok());
    view.sync_controls();
    auto& first = child(ui.root(), 0);
    AV_CHECK(static_cast<av::ui::Toggle&>(child(first, 3)).on());
}

AV_TEST("Meters follow the mixer after sync_meters") {
    auto created = Mixer::create(48000, 1, 0, 256);
    AV_CHECK(created.ok());
    auto mixer = std::move(created).value();
    av::ui::Ui ui(420.0f, 340.0f);
    MixerView view(ui, *mixer, {"A"});

    std::vector<float> samples(256, 0.8f);
    std::vector<float> out(512, 0.0f);
    AudioBufferView output{out.data(), 2, 256};
    ConstAudioBufferView input{samples.data(), 1, 256};
    mixer->process(output, std::span<const ConstAudioBufferView>(&input, 1),
                   TransportInfo{true, 0});

    auto& meter = static_cast<av::ui::Meter&>(child(child(ui.root(), 0), 5));
    AV_CHECK(meter.level() == 0.0f);
    view.sync_meters();
    AV_CHECK(meter.level() > 0.0f);
    AV_CHECK(meter.level() <= 1.0f);
}

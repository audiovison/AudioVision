#include "av/mixer/MixerView.hpp"

#include "av/ui/Layout.hpp"
#include "av/ui/Widgets.hpp"

#include <algorithm>
#include <cmath>
#include <memory>

namespace av::mixer {

namespace {

constexpr float kColumnWidth = 74.0f;
constexpr float kColumnHeight = 300.0f;

std::unique_ptr<av::ui::Slider>
make_slider(float value, av::ui::Orientation orientation = av::ui::Orientation::Horizontal) {
    auto slider = std::make_unique<av::ui::Slider>(orientation);
    slider->set_value(value);
    return slider;
}

} // namespace

float fader_to_gain(float position) noexcept {
    const float p = std::clamp(std::isfinite(position) ? position : 0.0f, 0.0f, 1.0f);
    return 2.0f * p * p;
}

float gain_to_fader(float gain) noexcept {
    const float g = std::clamp(std::isfinite(gain) ? gain : 0.0f, 0.0f, 2.0f);
    return std::sqrt(g / 2.0f);
}

MixerView::MixerView(av::ui::Ui& ui, Mixer& mixer, const std::vector<std::string>& names)
    : mixer_(mixer) {
    av::ui::Panel& root = ui.root();
    root.bounds = av::ui::Rect{0.0f, 0.0f, root.bounds.width, root.bounds.height};

    strips_.reserve(mixer.strip_count());
    for (std::size_t s = 0; s < mixer.strip_count(); ++s) {
        const std::string name = s < names.size() ? names[s] : "Strip " + std::to_string(s + 1);
        auto column = std::make_unique<av::ui::Panel>(true);
        column->preferred = av::ui::Size{kColumnWidth, kColumnHeight};

        auto label = std::make_unique<av::ui::Label>(name, 1);
        label->preferred = av::ui::Size{0.0f, 12.0f};

        auto pan = make_slider((mixer.strip_pan(s) + 1.0f) / 2.0f);
        pan->preferred = av::ui::Size{0.0f, 14.0f};

        auto fader = make_slider(gain_to_fader(mixer.strip_gain(s)), av::ui::Orientation::Vertical);
        fader->preferred = av::ui::Size{0.0f, 160.0f};

        auto mute = std::make_unique<av::ui::Toggle>();
        mute->set_on(mixer.strip_muted(s));
        mute->preferred = av::ui::Size{0.0f, 18.0f};

        auto solo = std::make_unique<av::ui::Toggle>();
        solo->set_on(mixer.strip_soloed(s));
        solo->preferred = av::ui::Size{0.0f, 18.0f};

        auto meter = std::make_unique<av::ui::Meter>();
        meter->preferred = av::ui::Size{0.0f, 12.0f};

        Column col;
        col.fader = fader.get();
        col.pan = pan.get();
        col.mute = mute.get();
        col.solo = solo.get();
        col.meter = meter.get();

        const std::size_t index = s;
        Mixer* target = &mixer_;
        fader->on_change = [target, index](float value) {
            (void)target->set_strip_gain(index, fader_to_gain(value));
        };
        pan->on_change = [target, index](float value) {
            (void)target->set_strip_pan(index, std::clamp(value * 2.0f - 1.0f, -1.0f, 1.0f));
        };
        mute->on_change = [target, index](bool on) { (void)target->set_strip_mute(index, on); };
        solo->on_change = [target, index](bool on) { (void)target->set_strip_solo(index, on); };

        column->add_child(std::move(label));
        column->add_child(std::move(pan));
        column->add_child(std::move(fader));
        column->add_child(std::move(mute));
        column->add_child(std::move(solo));
        column->add_child(std::move(meter));
        root.add_child(std::move(column));
        strips_.push_back(col);
    }

    // Master column: fader and meter only.
    auto master = std::make_unique<av::ui::Panel>(true);
    master->preferred = av::ui::Size{kColumnWidth, kColumnHeight};
    auto master_label = std::make_unique<av::ui::Label>("Master", 1);
    master_label->preferred = av::ui::Size{0.0f, 12.0f};
    auto master_fader =
        make_slider(gain_to_fader(mixer.master_gain()), av::ui::Orientation::Vertical);
    master_fader->preferred = av::ui::Size{0.0f, 160.0f};
    auto master_mute = std::make_unique<av::ui::Toggle>();
    master_mute->preferred = av::ui::Size{0.0f, 18.0f};
    auto master_meter = std::make_unique<av::ui::Meter>();
    master_meter->preferred = av::ui::Size{0.0f, 12.0f};

    master_.fader = master_fader.get();
    master_.mute = master_mute.get();
    master_.meter = master_meter.get();
    master_fader->on_change = [target = &mixer_](float value) {
        (void)target->set_master_gain(fader_to_gain(value));
    };
    master_mute->on_change = [target = &mixer_](bool on) { (void)target->set_master_mute(on); };

    master->add_child(std::move(master_label));
    master->add_child(std::move(master_fader));
    master->add_child(std::move(master_mute));
    master->add_child(std::move(master_meter));
    root.add_child(std::move(master));

    // Row first: it sets each column's bounds. Then each column lays out its own widgets.
    av::ui::layout_row(root, 12.0f, 12.0f);
    for (const auto& column : root.children()) {
        av::ui::layout_column(*column, 6.0f, 6.0f);
    }
}

void MixerView::sync_meters() {
    for (std::size_t s = 0; s < strips_.size(); ++s) {
        strips_[s].meter->set_level(mixer_.strip_peak(s));
    }
    master_.meter->set_level(mixer_.master_peak());
}

void MixerView::sync_controls() {
    for (std::size_t s = 0; s < strips_.size(); ++s) {
        strips_[s].fader->set_value(gain_to_fader(mixer_.strip_gain(s)));
        strips_[s].pan->set_value((mixer_.strip_pan(s) + 1.0f) / 2.0f);
        strips_[s].mute->set_on(mixer_.strip_muted(s));
        strips_[s].solo->set_on(mixer_.strip_soloed(s));
    }
    master_.fader->set_value(gain_to_fader(mixer_.master_gain()));
}

} // namespace av::mixer

#include "av/ui/Widgets.hpp"

#include "av/ui/Font.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

namespace av::ui {

namespace {

float clamp01(float value) noexcept {
    if (!(value == value)) { // NaN
        return 0.0f;
    }
    return std::clamp(value, 0.0f, 1.0f);
}

} // namespace

// ---- Panel ------------------------------------------------------------------

Panel::Panel(bool filled) : filled_(filled) {}

void Panel::paint(Canvas& canvas, const Theme& theme) const {
    if (filled_) {
        canvas.fill_rect(bounds, theme.panel);
    }
}

// ---- Button -----------------------------------------------------------------

Button::Button(std::string label) : label_(std::move(label)) {
    preferred = Size{0.0f, 36.0f};
}

void Button::paint(Canvas& canvas, const Theme& theme) const {
    canvas.fill_rect(bounds, pressed_ ? theme.accent_pressed : theme.accent);
    canvas.outline_rect(bounds, 1.0f, theme.border);
    draw_text_centered(canvas, bounds, label_, theme.text, 2);
}

bool Button::on_pointer(const PointerEvent& event) {
    switch (event.action) {
    case PointerAction::Down:
        pressed_ = true;
        return true;
    case PointerAction::Move:
        return pressed_;
    case PointerAction::Up: {
        const bool released_inside = bounds.contains(event.position);
        const bool was_pressed = pressed_;
        pressed_ = false;
        if (was_pressed && released_inside && on_click) {
            on_click();
        }
        return true;
    }
    }
    return false;
}

// ---- Label ------------------------------------------------------------------

Label::Label(std::string text, int scale) : text_(std::move(text)), scale_(scale) {
    preferred = Size{0.0f, static_cast<float>(text_height(scale_))};
}

void Label::set_text(std::string text) {
    text_ = std::move(text);
}

void Label::paint(Canvas& canvas, const Theme& theme) const {
    const float y =
        bounds.y + std::floor((bounds.height - static_cast<float>(text_height(scale_))) / 2.0f);
    draw_text(canvas, Point{bounds.x, y}, text_, theme.text, scale_);
}

// ---- Slider -----------------------------------------------------------------

Slider::Slider(Orientation orientation) : orientation_(orientation) {
    preferred = orientation == Orientation::Horizontal ? Size{0.0f, 24.0f} : Size{24.0f, 0.0f};
}

void Slider::set_value(float value) noexcept {
    value_ = clamp01(value);
}

void Slider::paint(Canvas& canvas, const Theme& theme) const {
    const float track_thickness = 6.0f;
    const float knob_thickness = 10.0f;
    if (orientation_ == Orientation::Horizontal) {
        const float track_y = bounds.y + (bounds.height - track_thickness) / 2.0f;
        canvas.fill_rect(Rect{bounds.x, track_y, bounds.width, track_thickness}, theme.track);
        canvas.fill_rect(Rect{bounds.x, track_y, bounds.width * value_, track_thickness},
                         theme.accent);
        const float knob_x = bounds.x + bounds.width * value_ - knob_thickness / 2.0f;
        canvas.fill_rect(Rect{knob_x, bounds.y, knob_thickness, bounds.height}, theme.knob);
    } else {
        const float track_x = bounds.x + (bounds.width - track_thickness) / 2.0f;
        canvas.fill_rect(Rect{track_x, bounds.y, track_thickness, bounds.height}, theme.track);
        const float filled = bounds.height * value_;
        canvas.fill_rect(Rect{track_x, bounds.bottom() - filled, track_thickness, filled},
                         theme.accent);
        const float knob_y = bounds.bottom() - bounds.height * value_ - knob_thickness / 2.0f;
        canvas.fill_rect(Rect{bounds.x, knob_y, bounds.width, knob_thickness}, theme.knob);
    }
}

bool Slider::on_pointer(const PointerEvent& event) {
    if (event.action == PointerAction::Up) {
        dragging_ = false;
        return true;
    }
    if (event.action == PointerAction::Down) {
        dragging_ = true;
    }
    const float length = orientation_ == Orientation::Horizontal ? bounds.width : bounds.height;
    if (!dragging_ || length <= 0.0f) {
        return false;
    }
    const float value = orientation_ == Orientation::Horizontal
                            ? clamp01((event.position.x - bounds.x) / bounds.width)
                            : clamp01((bounds.bottom() - event.position.y) / bounds.height);
    if (value != value_) {
        value_ = value;
        if (on_change) {
            on_change(value_);
        }
    }
    return true;
}

// ---- Toggle -----------------------------------------------------------------

Toggle::Toggle() {
    preferred = Size{0.0f, 28.0f};
}

void Toggle::set_on(bool on) noexcept {
    on_ = on;
}

void Toggle::paint(Canvas& canvas, const Theme& theme) const {
    canvas.fill_rect(bounds, on_ ? theme.accent : theme.track);
    canvas.outline_rect(bounds, 1.0f, theme.border);
    const float knob = bounds.height - 6.0f;
    const float knob_x = on_ ? bounds.right() - knob - 3.0f : bounds.x + 3.0f;
    canvas.fill_rect(Rect{knob_x, bounds.y + 3.0f, knob, knob}, theme.knob);
}

bool Toggle::on_pointer(const PointerEvent& event) {
    switch (event.action) {
    case PointerAction::Down:
        pressed_ = true;
        return true;
    case PointerAction::Move:
        return pressed_;
    case PointerAction::Up: {
        const bool released_inside = bounds.contains(event.position);
        const bool was_pressed = pressed_;
        pressed_ = false;
        if (was_pressed && released_inside) {
            on_ = !on_;
            if (on_change) {
                on_change(on_);
            }
        }
        return true;
    }
    }
    return false;
}

// ---- Meter ------------------------------------------------------------------

Meter::Meter() {
    preferred = Size{0.0f, 18.0f};
}

float Meter::normalized(float linear) noexcept {
    // -60 dB .. 0 dB maps to 0 .. 1. Silence and NaN map to 0. Values above 0 dB are clipped to 1.
    if (!(linear > 0.0f)) {
        return 0.0f;
    }
    const float db = 20.0f * std::log10(std::max(linear, std::numeric_limits<float>::min()));
    return clamp01((db + 60.0f) / 60.0f);
}

void Meter::set_level(float linear) noexcept {
    level_ = normalized(linear);
}

void Meter::paint(Canvas& canvas, const Theme& theme) const {
    canvas.fill_rect(bounds, theme.track);
    const Color fill = level_ > 0.85f ? theme.meter_high : theme.meter_low;
    canvas.fill_rect(Rect{bounds.x, bounds.y, bounds.width * level_, bounds.height}, fill);
    canvas.outline_rect(bounds, 1.0f, theme.border);
}

} // namespace av::ui

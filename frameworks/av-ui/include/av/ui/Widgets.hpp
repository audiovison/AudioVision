#pragma once

#include "av/ui/Widget.hpp"

#include <functional>
#include <string>

namespace av::ui {

// Plain container. Optionally paints a panel background.
class Panel final : public Widget {
public:
    explicit Panel(bool filled = true);
    void paint(Canvas& canvas, const Theme& theme) const override;

private:
    bool filled_;
};

// Push button. Fires on_click when the pointer is released over the button after pressing it.
// The label is stored for later text rendering; text drawing is not part of M06.
class Button final : public Widget {
public:
    explicit Button(std::string label = {});

    std::function<void()> on_click;

    [[nodiscard]] bool pressed() const noexcept { return pressed_; }
    [[nodiscard]] const std::string& label() const noexcept { return label_; }

    void paint(Canvas& canvas, const Theme& theme) const override;
    bool on_pointer(const PointerEvent& event) override;

private:
    std::string label_;
    bool pressed_ = false;
};

// Text label, left-aligned and vertically centred in its bounds.
class Label final : public Widget {
public:
    explicit Label(std::string text = {}, int scale = 1);

    void set_text(std::string text);
    [[nodiscard]] const std::string& text() const noexcept { return text_; }

    void paint(Canvas& canvas, const Theme& theme) const override;

private:
    std::string text_;
    int scale_;
};

// Horizontal slider with a value in [0, 1]. Dragging keeps updating the value outside the bounds.
enum class Orientation : std::uint8_t { Horizontal, Vertical };

class Slider final : public Widget {
public:
    // Horizontal: value 0 at the left edge. Vertical: value 0 at the bottom edge.
    explicit Slider(Orientation orientation = Orientation::Horizontal);

    std::function<void(float)> on_change;

    [[nodiscard]] float value() const noexcept { return value_; }
    void set_value(float value) noexcept; // clamped to [0, 1]; does not call on_change

    void paint(Canvas& canvas, const Theme& theme) const override;
    bool on_pointer(const PointerEvent& event) override;

private:
    Orientation orientation_;
    float value_ = 0.0f;
    bool dragging_ = false;
};

// On/off switch. Toggles when the pointer is released over it.
class Toggle final : public Widget {
public:
    Toggle();

    std::function<void(bool)> on_change;

    [[nodiscard]] bool on() const noexcept { return on_; }
    void set_on(bool on) noexcept; // does not call on_change

    void paint(Canvas& canvas, const Theme& theme) const override;
    bool on_pointer(const PointerEvent& event) override;

private:
    bool on_ = false;
    bool pressed_ = false;
};

// Level bar for a linear amplitude. The scale runs from -60 dB (empty) to 0 dB (full).
// The UI thread calls set_level(); the audio side publishes its value through an atomic or a queue.
class Meter final : public Widget {
public:
    Meter();

    void set_level(float linear) noexcept;
    [[nodiscard]] float level() const noexcept { return level_; } // normalised 0..1

    // Maps a linear amplitude to the 0..1 scale. Silence, negatives and NaN map to 0.
    [[nodiscard]] static float normalized(float linear) noexcept;

    void paint(Canvas& canvas, const Theme& theme) const override;

private:
    float level_ = 0.0f;
};

} // namespace av::ui

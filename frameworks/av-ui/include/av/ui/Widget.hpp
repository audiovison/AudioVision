#pragma once

#include "av/ui/Canvas.hpp"
#include "av/ui/Geometry.hpp"

#include <memory>
#include <vector>

namespace av::ui {

// Colours used by the built-in widgets.
struct Theme {
    Color background = Color::rgb(24, 24, 28);
    Color panel = Color::rgb(40, 40, 48);
    Color track = Color::rgb(62, 62, 72);
    Color accent = Color::rgb(80, 160, 255);
    Color accent_pressed = Color::rgb(50, 110, 200);
    Color knob = Color::rgb(230, 230, 236);
    Color meter_low = Color::rgb(60, 200, 120);
    Color meter_high = Color::rgb(235, 80, 60);
    Color border = Color::rgb(90, 90, 104);
    Color text = Color::rgb(235, 235, 240);
};

enum class PointerAction : std::uint8_t { Down, Move, Up };

struct PointerEvent {
    PointerAction action = PointerAction::Down;
    Point position{};
};

// Base class for everything on screen. Bounds are absolute canvas coordinates.
// Widgets run on the UI thread only; they never touch the audio thread directly.
class Widget {
public:
    Widget() = default;
    Widget(const Widget&) = delete;
    Widget& operator=(const Widget&) = delete;
    virtual ~Widget() = default;

    Rect bounds{};
    Size preferred{}; // used by the layout helpers; a zero dimension means "no preference"
    bool visible = true;

    Widget& add_child(std::unique_ptr<Widget> child);
    [[nodiscard]] const std::vector<std::unique_ptr<Widget>>& children() const noexcept {
        return children_;
    }

    // Draws this widget only. Children are drawn by paint_tree().
    virtual void paint(Canvas& canvas, const Theme& theme) const;
    // Returns true when the widget takes the event. A Down that returns true captures the pointer
    // until the matching Up.
    virtual bool on_pointer(const PointerEvent& event);

    // Deepest visible widget under the point, or nullptr.
    [[nodiscard]] Widget* hit_test(Point point) noexcept;
    void paint_tree(Canvas& canvas, const Theme& theme) const;

private:
    std::vector<std::unique_ptr<Widget>> children_;
};

} // namespace av::ui

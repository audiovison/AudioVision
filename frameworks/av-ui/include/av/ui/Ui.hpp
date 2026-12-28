#pragma once

#include "av/ui/Widgets.hpp"

#include <memory>

namespace av::ui {

// Owns the widget tree, routes pointer input and renders it into a canvas.
//
// Input routing: a Down goes to the topmost widget under the point. If that widget accepts it,
// it captures the pointer, and Move and Up go to it until the Up.
class Ui {
public:
    Ui(float width, float height);
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    [[nodiscard]] Panel& root() noexcept { return *root_; }

    // Paints the whole tree, root first.
    void render(Canvas& canvas, const Theme& theme) const;

    // Returns true when a widget consumed the event.
    bool dispatch(const PointerEvent& event);

    [[nodiscard]] const Widget* captured() const noexcept { return captured_; }

private:
    std::unique_ptr<Panel> root_;
    Widget* captured_ = nullptr;
};

} // namespace av::ui

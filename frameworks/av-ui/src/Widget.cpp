#include "av/ui/Widget.hpp"

namespace av::ui {

Widget& Widget::add_child(std::unique_ptr<Widget> child) {
    children_.push_back(std::move(child));
    return *children_.back();
}

void Widget::paint(Canvas& /*canvas*/, const Theme& /*theme*/) const {}

bool Widget::on_pointer(const PointerEvent& /*event*/) {
    return false;
}

Widget* Widget::hit_test(Point point) noexcept {
    if (!visible || !bounds.contains(point)) {
        return nullptr;
    }
    // Later children are drawn on top, so they are tested first.
    for (auto it = children_.rbegin(); it != children_.rend(); ++it) {
        if (Widget* hit = (*it)->hit_test(point)) {
            return hit;
        }
    }
    return this;
}

void Widget::paint_tree(Canvas& canvas, const Theme& theme) const {
    if (!visible) {
        return;
    }
    paint(canvas, theme);
    for (const auto& child : children_) {
        child->paint_tree(canvas, theme);
    }
}

} // namespace av::ui

#include "av/ui/Layout.hpp"

namespace av::ui {

void layout_column(Widget& parent, float padding, float spacing) {
    const Rect inner = parent.bounds.inset(padding);
    float y = inner.y;
    for (const auto& child : parent.children()) {
        if (!child->visible) {
            continue;
        }
        child->bounds = Rect{inner.x, y, inner.width, child->preferred.height};
        y += child->preferred.height + spacing;
    }
}

void layout_row(Widget& parent, float padding, float spacing) {
    const Rect inner = parent.bounds.inset(padding);
    float x = inner.x;
    for (const auto& child : parent.children()) {
        if (!child->visible) {
            continue;
        }
        child->bounds = Rect{x, inner.y, child->preferred.width, inner.height};
        x += child->preferred.width + spacing;
    }
}

} // namespace av::ui

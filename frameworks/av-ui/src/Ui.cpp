#include "av/ui/Ui.hpp"

namespace av::ui {

Ui::Ui(float width, float height) : root_(std::make_unique<Panel>(true)) {
    root_->bounds = Rect{0.0f, 0.0f, width, height};
}

void Ui::render(Canvas& canvas, const Theme& theme) const {
    canvas.clear(theme.background);
    root_->paint_tree(canvas, theme);
}

bool Ui::dispatch(const PointerEvent& event) {
    switch (event.action) {
    case PointerAction::Down: {
        Widget* target = root_->hit_test(event.position);
        if (target != nullptr && target->on_pointer(event)) {
            captured_ = target;
            return true;
        }
        return false;
    }
    case PointerAction::Move:
        return captured_ != nullptr && captured_->on_pointer(event);
    case PointerAction::Up: {
        Widget* target = captured_;
        captured_ = nullptr;
        return target != nullptr && target->on_pointer(event);
    }
    }
    return false;
}

} // namespace av::ui

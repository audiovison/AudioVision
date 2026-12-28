#pragma once

namespace av::ui {

struct Point {
    float x = 0.0f;
    float y = 0.0f;
};

struct Size {
    float width = 0.0f;
    float height = 0.0f;
};

// Axis-aligned rectangle. Edges are inclusive on the left and top, exclusive on the right and
// bottom.
struct Rect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    [[nodiscard]] float right() const noexcept { return x + width; }
    [[nodiscard]] float bottom() const noexcept { return y + height; }
    [[nodiscard]] bool empty() const noexcept { return !(width > 0.0f && height > 0.0f); }

    [[nodiscard]] bool contains(Point p) const noexcept {
        return p.x >= x && p.x < right() && p.y >= y && p.y < bottom();
    }

    [[nodiscard]] Rect inset(float amount) const noexcept {
        return Rect{x + amount, y + amount, width - 2.0f * amount, height - 2.0f * amount};
    }

    [[nodiscard]] Rect intersect(const Rect& other) const noexcept {
        const float left = x > other.x ? x : other.x;
        const float top = y > other.y ? y : other.y;
        const float r = right() < other.right() ? right() : other.right();
        const float b = bottom() < other.bottom() ? bottom() : other.bottom();
        if (r <= left || b <= top) {
            return Rect{left, top, 0.0f, 0.0f};
        }
        return Rect{left, top, r - left, b - top};
    }
};

} // namespace av::ui

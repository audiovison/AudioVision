#include "av/ui/Canvas.hpp"

#include <algorithm>
#include <cmath>

namespace av::ui {

namespace {
int clamp_dimension(int value) noexcept {
    return std::clamp(value, 0, Canvas::kMaxDimension);
}
} // namespace

Canvas::Canvas(int width, int height)
    : width_(clamp_dimension(width)), height_(clamp_dimension(height)),
      pixels_(static_cast<std::size_t>(width_) * static_cast<std::size_t>(height_) * 4, 0) {}

Color Canvas::pixel(int x, int y) const noexcept {
    if (x < 0 || y < 0 || x >= width_ || y >= height_) {
        return Color{0, 0, 0, 0};
    }
    const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                           static_cast<std::size_t>(x)) *
                          4;
    return Color{pixels_[i], pixels_[i + 1], pixels_[i + 2], pixels_[i + 3]};
}

void Canvas::clear(Color color) noexcept {
    for (std::size_t i = 0; i < pixels_.size(); i += 4) {
        pixels_[i] = color.r;
        pixels_[i + 1] = color.g;
        pixels_[i + 2] = color.b;
        pixels_[i + 3] = color.a;
    }
}

void Canvas::put(int x, int y, Color color) noexcept {
    const std::size_t i = (static_cast<std::size_t>(y) * static_cast<std::size_t>(width_) +
                           static_cast<std::size_t>(x)) *
                          4;
    if (color.a == 255) {
        pixels_[i] = color.r;
        pixels_[i + 1] = color.g;
        pixels_[i + 2] = color.b;
        pixels_[i + 3] = 255;
        return;
    }
    if (color.a == 0) {
        return;
    }
    // Source-over blend in integer arithmetic.
    const unsigned alpha = color.a;
    const unsigned inverse = 255 - alpha;
    pixels_[i] = static_cast<std::uint8_t>((color.r * alpha + pixels_[i] * inverse) / 255);
    pixels_[i + 1] = static_cast<std::uint8_t>((color.g * alpha + pixels_[i + 1] * inverse) / 255);
    pixels_[i + 2] = static_cast<std::uint8_t>((color.b * alpha + pixels_[i + 2] * inverse) / 255);
    pixels_[i + 3] =
        static_cast<std::uint8_t>(std::min<unsigned>(255, alpha + pixels_[i + 3] * inverse / 255));
}

void Canvas::fill_rect(Rect rect, Color color) noexcept {
    if (rect.empty()) {
        return;
    }
    const Rect canvas_rect{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_)};
    const Rect clipped = rect.intersect(canvas_rect);
    if (clipped.empty()) {
        return;
    }
    const int x0 = static_cast<int>(std::floor(clipped.x));
    const int y0 = static_cast<int>(std::floor(clipped.y));
    const int x1 = std::min(width_, static_cast<int>(std::ceil(clipped.right())));
    const int y1 = std::min(height_, static_cast<int>(std::ceil(clipped.bottom())));
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            put(x, y, color);
        }
    }
}

void Canvas::outline_rect(Rect rect, float thickness, Color color) noexcept {
    if (rect.empty() || thickness <= 0.0f) {
        return;
    }
    const float t = std::min(thickness, std::min(rect.width, rect.height) / 2.0f);
    fill_rect(Rect{rect.x, rect.y, rect.width, t}, color);            // top
    fill_rect(Rect{rect.x, rect.bottom() - t, rect.width, t}, color); // bottom
    fill_rect(Rect{rect.x, rect.y, t, rect.height}, color);           // left
    fill_rect(Rect{rect.right() - t, rect.y, t, rect.height}, color); // right
}

} // namespace av::ui

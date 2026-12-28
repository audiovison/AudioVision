#pragma once

#include "av/ui/Geometry.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace av::ui {

struct Color {
    std::uint8_t r = 0;
    std::uint8_t g = 0;
    std::uint8_t b = 0;
    std::uint8_t a = 255;

    static constexpr Color rgb(std::uint8_t r, std::uint8_t g, std::uint8_t b) noexcept {
        return Color{r, g, b, 255};
    }
};

// A software RGBA8 framebuffer. Drawing is clipped to the canvas, so out-of-range rectangles are
// safe.
class Canvas {
public:
    // Dimensions are clamped to [0, kMaxDimension].
    Canvas(int width, int height);

    [[nodiscard]] int width() const noexcept { return width_; }
    [[nodiscard]] int height() const noexcept { return height_; }
    [[nodiscard]] const std::uint8_t* data() const noexcept { return pixels_.data(); }
    [[nodiscard]] std::size_t byte_size() const noexcept { return pixels_.size(); }

    [[nodiscard]] Color pixel(int x, int y) const noexcept;

    void clear(Color color) noexcept;
    // Blends `color` over the existing pixels when its alpha is below 255.
    void fill_rect(Rect rect, Color color) noexcept;
    void outline_rect(Rect rect, float thickness, Color color) noexcept;

    static constexpr int kMaxDimension = 8192;

private:
    void put(int x, int y, Color color) noexcept;

    int width_ = 0;
    int height_ = 0;
    std::vector<std::uint8_t> pixels_;
};

} // namespace av::ui

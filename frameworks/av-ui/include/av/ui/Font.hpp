#pragma once

#include "av/ui/Canvas.hpp"
#include "av/ui/Geometry.hpp"

#include <string_view>

namespace av::ui {

// AudioVision 5x7 bitmap font (project-owned design, see docs/fonts/README.md).
// Covers printable ASCII 32..126. Lowercase letters are separate glyphs. Any other character
// is drawn as '?'.
//
// Text is scaled by an integer factor: each font pixel becomes a scale x scale block.
// Layout: glyph width 5, advance 6 (one pixel of spacing), height 7, all times the scale.
struct FontMetrics {
    static constexpr int kGlyphWidth = 5;
    static constexpr int kGlyphHeight = 7;
    static constexpr int kAdvance = 6;
};

// Scales are clamped to [1, 16].
[[nodiscard]] int text_width(std::string_view text, int scale = 1) noexcept;
[[nodiscard]] int text_height(int scale = 1) noexcept;

// Draws text with its top-left corner at `origin`. Pixels are source-over blended.
void draw_text(Canvas& canvas, Point origin, std::string_view text, Color color,
               int scale = 1) noexcept;

// Draws text centred inside `box`, both horizontally and vertically (rounded down to whole pixels).
void draw_text_centered(Canvas& canvas, Rect box, std::string_view text, Color color,
                        int scale = 1) noexcept;

// Returns row `row` (0..6) of the glyph for `ch`, as 5 bits with bit 4 as the left column.
[[nodiscard]] std::uint8_t glyph_row(char ch, int row) noexcept;

} // namespace av::ui

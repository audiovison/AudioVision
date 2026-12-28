#include "av/ui/Font.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace av::ui {

namespace {

#include "FontData.inc"

constexpr int kFallbackGlyph = '?' - 32;
constexpr int kGlyphCount = 95;

int clamp_scale(int scale) noexcept {
    return std::clamp(scale, 1, 16);
}

// Index into kFontRows for a character, using the fallback for anything outside printable ASCII.
int glyph_index(char ch) noexcept {
    const auto code = static_cast<unsigned char>(ch);
    if (code < 32 || code > 126) {
        return kFallbackGlyph;
    }
    return code - 32;
}

} // namespace

std::uint8_t glyph_row(char ch, int row) noexcept {
    if (row < 0 || row >= FontMetrics::kGlyphHeight) {
        return 0;
    }
    static_assert(kGlyphCount == 95);
    return kFontRows[glyph_index(ch)][row];
}

int text_width(std::string_view text, int scale) noexcept {
    if (text.empty()) {
        return 0;
    }
    const int s = clamp_scale(scale);
    const int count = static_cast<int>(text.size());
    // The last glyph has no trailing spacing.
    return ((count - 1) * FontMetrics::kAdvance + FontMetrics::kGlyphWidth) * s;
}

int text_height(int scale) noexcept {
    return FontMetrics::kGlyphHeight * clamp_scale(scale);
}

void draw_text(Canvas& canvas, Point origin, std::string_view text, Color color,
               int scale) noexcept {
    const int s = clamp_scale(scale);
    const auto base_x = static_cast<float>(std::lround(origin.x));
    const auto base_y = static_cast<float>(std::lround(origin.y));
    float pen_x = base_x;
    for (const char ch : text) {
        for (int row = 0; row < FontMetrics::kGlyphHeight; ++row) {
            const std::uint8_t bits = glyph_row(ch, row);
            for (int col = 0; col < FontMetrics::kGlyphWidth; ++col) {
                if ((bits >> (FontMetrics::kGlyphWidth - 1 - col)) & 1u) {
                    canvas.fill_rect(Rect{pen_x + static_cast<float>(col * s),
                                          base_y + static_cast<float>(row * s),
                                          static_cast<float>(s), static_cast<float>(s)},
                                     color);
                }
            }
        }
        pen_x += static_cast<float>(FontMetrics::kAdvance * s);
    }
}

void draw_text_centered(Canvas& canvas, Rect box, std::string_view text, Color color,
                        int scale) noexcept {
    const float x =
        box.x + std::floor((box.width - static_cast<float>(text_width(text, scale))) / 2.0f);
    const float y =
        box.y + std::floor((box.height - static_cast<float>(text_height(scale))) / 2.0f);
    draw_text(canvas, Point{x, y}, text, color, scale);
}

} // namespace av::ui

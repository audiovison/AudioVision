# AudioVision UI font

The UI uses a project-owned 5x7 bitmap font for printable ASCII (codes 32..126).

## Origin

- The glyph shapes were designed for this project. They are not copied from any third-party font, so no font licence applies.
- The design lives in `tools/font/generate_font.py` as one 7-row bit pattern per glyph (5 bits per row, most significant bit on the left).
- Characters outside printable ASCII draw the `?` glyph.

## Generator

Regenerate the table after changing the glyph design:

    python3 tools/font/generate_font.py

This writes `frameworks/av-ui/src/FontData.inc`, which is included inside an anonymous namespace in `frameworks/av-ui/src/Font.cpp`. Do not edit `FontData.inc` by hand.

## Metrics

- Glyph cell: 5 x 7 pixels at scale 1.
- Spacing: 1 pixel between glyphs.
- `text_width(text, scale)` = `n * 5 * s + (n - 1) * s` for `n` characters (0 for an empty string).
- `text_height(scale)` = `7 * s`.
- Scale is clamped to 1..16.

## Limits

- Fixed size, no anti-aliasing, no kerning, no proportional spacing.
- Lowercase letters have their own glyphs.

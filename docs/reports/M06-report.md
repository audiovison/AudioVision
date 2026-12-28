# M06 Report: Custom UI Framework (software)

Branch: `feature/m06-ui-framework` (base: `main`, which contains M00–M05).

## Delivered (`frameworks/av-ui`, depends only on av-core)
- **Geometry**: `Point`, `Size`, `Rect` (half-open edges, `intersect`, `inset`).
- **Canvas**: software RGBA8 framebuffer with clipped `fill_rect`, `outline_rect`, source-over blending and safe `pixel()` reads.
- **Text rendering** (added this milestone): a project-owned 5×7 bitmap font for printable ASCII. `text_width`, `text_height`, `draw_text`, `draw_text_centered`, `glyph_row`. Scale is clamped to 1..16. The glyph design is original and documented in `docs/fonts/README.md`. The generator is `tools/font/generate_font.py`, which writes `frameworks/av-ui/src/FontData.inc`.
- **Widget tree**: `Widget` base class with absolute bounds, visibility, children, `hit_test` (topmost first) and `paint_tree`. Widgets are UI-thread only. `Theme` has a `text` colour.
- **Input**: `PointerEvent` (Down/Move/Up). `Ui::dispatch` sends Down to the topmost widget. A widget that accepts Down captures the pointer until Up, so drags continue outside the bounds.
- **Widgets**: `Panel`, `Button` (centred scale-2 label, fires on release inside after a press), `Label` (new, text at a chosen scale), `Slider` (value 0..1, drag clamps), `Toggle`, `Meter` (-60 dB..0 dB scale, colour change above 0.85).
- **Layout**: `layout_column` and `layout_row` with padding and spacing. Invisible children are skipped.
- **PNG snapshots**: `encode_png` / `write_png`, RGBA, stored deflate blocks, CRC-32 and Adler-32.
- **App**: `audiovision --ui-snapshot <file.png>` renders a demo screen with labels, button text, slider, toggle and three meters. The app entry point catches exceptions and returns 1.

## Scope decisions (not delivered)
- **Window and presentation** (Win32, X11/Wayland, GPU): not implemented. This sandbox has no display, and the Windows window path cannot be built or tested here. The UI renders into a `Canvas` that a platform layer will present later.
- **Keyboard and focus, scrolling, theming from files**: not implemented.
- **Compression**: PNG snapshots are uncompressed (about 900 KB at 640x360). Fine for tests and snapshots.
- **Font size and coverage**: one fixed 5×7 size, printable ASCII only. Other characters draw `?`. No anti-aliasing or proportional spacing.
- **Font licence**: not needed. The glyphs are original to this project, so no third-party font is used.

## Real-time separation
The UI does not run on the audio thread. The audio side publishes levels to the UI through atomics or a queue, and the UI calls `Meter::set_level()`. The engine never waits on UI state (architecture rule 1).

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: **158/158** pass (131 at M05, plus 27 UI and font tests). Run with `build/linux-gcc-debug/tests/unit/av_unit_tests`.
- ASan+UBSan (`-fsanitize=address,undefined`): 158/158, no reports.
- ThreadSanitizer: 158/158, no reports.
- `av-check` (clang-format, cppcheck with av-ui includes, configure, build, ctest): exit 0.
- cppcheck on `frameworks/av-ui/src` with `--enable=warning,performance,portability --std=c++20`: clean with cppcheck 2.22.0, 2.17.1 and 2.3.
- Visual check: `docs/reports/M06-ui-snapshot.png` (regenerated this milestone). The title, button label, column labels, slider at 0.6, toggle on, and three meters are all visible and correctly placed. The meter inputs are linear amplitudes, mapped to dB: 0.5 gives about 0.90 (red), 0.03 gives about 0.49 (green), 0.95 gives about 0.99 (red).
- Not run this session: Clang, ALSA-OFF build, and the Windows MSVC CI job (it runs on the PR).

## Problems found during this milestone
- Two test expectations were wrong in the new font tests (`a` and `A` share row 5, so the test now compares row 3; and a scale-2 pixel test used the wrong column). The implementation was correct; the tests were fixed.
- Earlier cppcheck `throwInEntryPoint` in `main`. Fixed by catching exceptions at the entry point.
- Earlier MSVC C4324 and the M06 build failure (`av-check` exit 8) from the previous session. Its cause was not separately diagnosed, but the current `av-check` run exits 0.

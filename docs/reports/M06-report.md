# M06 Report: Custom UI Framework (software)

Branch: `feature/m06-ui-framework` (base: `main`, which contains M00–M05).

## Delivered (`frameworks/av-ui`, depends only on av-core)
- **Geometry**: `Point`, `Size`, `Rect` (half-open edges, `intersect`, `inset`).
- **Canvas**: software RGBA8 framebuffer with clipped `fill_rect`, `outline_rect`, source-over blending and safe `pixel()` reads.
- **Widget tree**: `Widget` base class with absolute bounds, visibility, children, `hit_test` (topmost first) and `paint_tree`. Widgets are UI-thread only.
- **Input**: `PointerEvent` (Down/Move/Up). `Ui::dispatch` sends Down to the topmost widget. A widget that accepts Down captures the pointer until Up, so drags continue outside the bounds.
- **Widgets**: `Panel`, `Button` (fires on release inside after a press), `Slider` (value 0..1, drag clamps), `Toggle`, `Meter` (-60 dB..0 dB scale, colour change above 0.85).
- **Layout**: `layout_column` and `layout_row` with padding and spacing. Invisible children are skipped.
- **PNG snapshots**: `encode_png` / `write_png`, RGBA, stored deflate blocks, CRC-32 and Adler-32 checked.
- **App**: `audiovision --ui-snapshot <file.png>` renders a demo screen. The app entry point now catches exceptions and returns 1.

## Scope decisions (not delivered)
- **Window and presentation** (Win32, X11/Wayland, GPU): not implemented. This sandbox has no display, and the Windows window path cannot be built or tested here. The UI renders into a `Canvas` that a platform layer will present later.
- **Text rendering**: not implemented. A font needs a license audit (M00 dependency rules). Button and labels store their text for later.
- **Compression**: PNG snapshots are uncompressed (about 900 KB at 640x360). Fine for tests and snapshots.
- **Keyboard and focus, scrolling, theming from files**: not implemented.

## Real-time separation
The UI does not run on the audio thread. The audio side publishes levels to the UI through atomics or a queue, and the UI calls `Meter::set_level()`. The engine never waits on UI state (architecture rule 1).

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: **148/148** pass (131 at M05, plus 17 UI tests). 
- ASan+UBSan (`-fno-sanitize-recover=all`): 148/148, no reports.
- ThreadSanitizer: 148/148, no reports.
- `av-check` (format, cppcheck with av-ui includes, build, ctest): passes.
- PNG: a separate decoder (zlib + CRC check of every chunk, then PIL) reads the 640x360 snapshot `docs/reports/M06-ui-snapshot.png`. Visual check: button, slider at 0.6, toggle on, and three meters placed at the expected dB positions (0.5 linear shows red at about 0.9, 0.03 linear shows green at 0.5, 0.95 linear is full red).
- Checksums match published vectors (CRC-32 of the fox sentence, Adler-32 of "Wikipedia").

## Problems found during this milestone
- Two test expectations were wrong (a -60 dB value mapped to 0.5, and the root panel covering the background). Implementation was right; tests fixed.
- cppcheck `throwInEntryPoint` in `main`. Fixed by catching exceptions at the entry point.

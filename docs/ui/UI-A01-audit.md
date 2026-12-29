# UI-A01: UI Foundation Audit

Scope: read-only review of the existing `av-ui` framework, the `av-mixer` UI (`MixerView`), and the M09 effects integration, against the AudioVision UI 2.0 brief. No framework code was rewritten. Repository state: `main` at `d4af0c9` (M08 merged). M09 is open as PR #10 (head `b2c7306`) and is not part of `main` yet.

## 1. What exists today (evidence from the repository)

| Area | Current state | Where |
|---|---|---|
| Canvas | Software RGBA8 framebuffer, source-over blend, clipped drawing, outline. Max 8192 px per side. | `av-ui/include/av/ui/Canvas.hpp` |
| Geometry | `Point`, `Size`, `Rect` in float. `Rect::contains` is half-open. | `Geometry.hpp` |
| Theme | One struct (`Theme`) with 10 colours. Lives in `Widget.hpp`. No semantic token layer, no named themes, no light theme. | `Widget.hpp` |
| Widget base | Tree of owned children, `bounds`, `preferred`, `visible`, `paint`, `on_pointer`, `hit_test`. | `Widget.hpp`, `Widget.cpp` |
| Widgets | `Panel`, `Button`, `Label`, `Slider` (horizontal or vertical), `Toggle`, `Meter`. | `Widgets.hpp/.cpp` |
| Layout | `layout_column` and `layout_row` only. Fixed padding and spacing. No constraints, no splitter, no docking. | `Layout.hpp/.cpp` |
| Input | Pointer only: Down, Move, Up. Capture on Down. No keyboard, no focus, no wheel, no text input. | `Ui.hpp/.cpp` |
| Text | Project 5×7 bitmap font for printable ASCII. Integer scale 1–16. Other characters draw `?`. | `Font.hpp`, `FontData.inc` |
| Output | PNG writer (stored deflate, uncompressed). Snapshot tools: `--ui-snapshot`, `--mixer-snapshot`. | `Png.hpp`, `applications/audiovision/src/main.cpp` |
| Mixer UI | `MixerView`: vertical faders (M09 fix), meters, pan, mute/solo, group and send labels. No insert or send editing, no routing UI, no effect UI. | `av-mixer/src/MixerView.cpp` |
| Tests | UI: 18 unit tests in `UiTests.cpp` and 10 in `FontTests.cpp`. Mixer UI: 4 in `MixerViewTests.cpp`. Full suite: 230 tests (GCC Debug, after M09). | `tests/unit/ui`, `tests/unit/mixer` |
| Window / platform | None. No window, no event loop, no GPU presentation. Deferred since M06. | — |
| Accessibility, animation, DPI scaling, i18n | None. | — |
| Design docs | `docs/fonts/README.md` and M06 report only. No design system doc. | `docs/` |

Verified by reading the code: the M06 report says the M06 snapshot was checked visually, and no UI test covers DPI or resize.

## 2. Gap analysis against the brief

### 2.1 Design system (UI-A02)

| Brief item | Status | Gap |
|---|---|---|
| Semantic colour tokens (AV_BG, AV_PANEL, AV_SURFACE, AV_BORDER, AV_ACCENT, AV_CYAN, AV_TEXT, AV_MUTED, AV_SUCCESS, AV_WARNING) | Missing. Current `Theme` has different names and values (for example background `#18181C`, accent `#50A0FF`). | Add a token layer. Keep `Theme` as a mapping from tokens, so existing widgets keep working. |
| Hardcoded colours in widgets | Widgets read `Theme` (checked in `Widgets.cpp` and `MixerView.cpp`). No literal colours in widget code. | Good. Keep this rule. |
| Typography: Inter, Noto Sans, JetBrains Mono | Not possible with the current font. The font is a 5×7 bitmap, one size, integer scaling only. | Requires a scalable font rasteriser. **Licence decision needed** (see 4). |
| 4-point spacing, sizes (button 32–38 px, toolbar 44–52 px, etc.) | No spacing scale in code. Sizes are per-widget constants. | Add spacing and size tokens. |
| Corner radius 6–10 px, dialog 12 px | Not supported. `fill_rect` only draws square corners. | Add a rounded-rect fill with anti-aliasing. |
| DPI scaling 100/125/150/200 % | Not supported. Font and layout use fixed pixel sizes. | Add a scale factor in the `Ui` or `Theme` layer. Blocked by font work for crisp text. |
| Shadows, subtle borders | Only outline_rect (solid). No shadow. | Add a border-token and an optional shadow. Keep it simple. |

### 2.2 Shell, docking, layout (UI-A03, UI-A04)

| Brief item | Status |
|---|---|
| Main window | Missing. No platform window. Needs Win32 (Windows) and X11 or Wayland (Linux). Neither can be shown in this sandbox (no display). The snapshot path is the only visual check possible here. |
| Menu bar, transport bar, status bar | Missing. |
| Workspace manager and presets | Missing. |
| Docking, tabs, splitters, saved layouts | Missing. `Layout` only has fixed column and row. The `Constraints` and `DockLayout` headers in the brief do not exist. |
| Multi-window and multi-monitor | Missing. |

### 2.3 Widgets (UI-A05)

| Brief item | Status |
|---|---|
| Button | Present (pressed state). No hover, focus or disabled states. |
| Slider | Present (horizontal and vertical). No fine-adjust (modifier key), no double-click reset, no value display. |
| Fader | Only as a vertical `Slider` inside `MixerView`. No dedicated `Fader` class. |
| Knob | Missing. |
| Meter | Present (linear to dB, green/red). No peak hold, no RMS, no clip indicator. |
| Toggle | Present. |
| Label | Present. |
| Waveform | Missing. |
| Selector / dropdown, dialog, tooltip | Missing. |

### 2.4 Event system and input

| Item | Status |
|---|---|
| Mouse down/move/up with capture | Present. |
| Right-click, double-click, wheel | Missing. |
| Keyboard and focus | Missing. Blocks the accessibility requirement. |
| Hit-test with `Rect::contains` (half-open) | Present. A pointer exactly on the right or bottom edge misses. This was noted in M08 and remains. |

### 2.5 Rendering

| Item | Status |
|---|---|
| Full-tree repaint every frame | Yes, `render` paints the whole tree. No dirty-rect tracking. Acceptable for now, but the brief's "no unnecessary full-screen redraws" target needs dirty-rect support. |
| Clipping | Present (canvas clip). No per-widget clip region. |
| Texture / image | Missing (`Texture.hpp` in the brief does not exist). |
| Waveform and meter drawing for large data | Missing. |

### 2.6 Audio integration (brief section 4.2)

| Rule | Status |
|---|---|
| UI does not block the audio callback | Good so far. The mixer exposes `Mixer::set_*` setters that are designed for the UI thread. The M09 effects use the same pattern, with control-thread design and a lock-free handoff. |
| No allocation in the audio callback | Verified by tests for the mixer and effects (`RealtimeTests.cpp`). |
| UI does not mutate DSP state directly | Mostly true. `MixerView` calls `Mixer` setters. Note that `Mixer` insert pointers are non-owning (M08 limit). A UI that adds or removes effects must keep the lifetime rule. |
| Meters use lock-free or bounded transfer | Meter reads in `MixerView` need to be checked when the UI is attached to a real audio engine. The current meter path is tested only in the software mixer. |
| Parameter coherence (snapshots) | M09 adds snapshot publication for EQ and filter. Mixer parameters are not snapshotted yet. |

## 3. Technical debt and risks

1. **Font.** The 5×7 bitmap font is the biggest blocker for the premium typography requirement. It cannot give smooth, DPI-scaled text. A rasteriser is required, and the licence question below must be settled first.
2. **Theme location.** `Theme` sits in `Widget.hpp`. Move it into a `theme/` folder with the token layer. This is a rename and move, not a rewrite.
3. **Half-open `Rect::contains`.** Affects hit tests at edges. Fix once, in `Geometry`, and add edge tests.
4. **No window layer.** The UI cannot yet be used interactively. UI-A03 must add a platform layer, and it must be kept out of `av-ui` core so the snapshot tests still run on Linux CI without a display.
5. **No keyboard or focus.** This blocks the accessibility goal. Needs an input model before UI-A05 widgets.
6. **Full-tree repaint.** Fine for the current widget count. It will not scale to a full DAW screen with waveforms.
7. **M09 has no UI for effects.** `MixerView` shows no inserts. An effect editor (EQ curve, delay controls) is part of UI-A09, not UI-A01.
8. **Test coverage of UI behaviour.** Existing tests cover geometry, pointer routing, layout and snapshots. There are no tests for DPI, theme switching, keyboard, or redraw regions. These must be added with the relevant sub-milestone.
9. **Branch model.** The brief asks for a `develop` branch. This repository has no `develop`. Either create it (a decision for the user), or follow the existing model (feature branches from `main`).
10. **Milestone numbering.** The brief maps UI-A09 to M09–M12. M09 is currently the effects PR, which has no UI. Confirm whether UI-A09 should wait until M10 and M11 exist.

## 4. Decisions needed from the user

1. **Font licence.** The brief names Inter, Noto Sans and JetBrains Mono. All three are under the SIL Open Font License. The project constraint says "any font must be original to this project", and no proprietary fonts may be used. Options:
   - (a) Use an OFL font with its licence file and notice in the repository (needs a documented licence audit, and changes the constraint).
   - (b) Design an original project font (large effort, but matches the constraint exactly).
   - (c) Keep the 5×7 bitmap font for now and defer typography until (a) or (b) is chosen.
2. **`develop` branch.** Create it, or keep feature branches from `main`.
3. **M09 merge before UI work.** PR #10 is open and CI is green. Merge it before starting UI-A02, so that UI branches start from the effects code.
4. **Window library.** The brief does not name one. Options are raw Win32 and X11 (no dependency, more code), or a small dependency such as SDL2 (needs a licence audit, and a new dependency rule). This is needed for UI-A03.
5. **Verification of visuals.** This sandbox has no display. UI-A03 and later visual checks will be limited to PNG snapshots unless a display or a Windows/Linux runner with a display is available.

### Decisions recorded (2026-12-28)

- 4.1 Font: option (c). Keep the 5×7 bitmap font. Typography is deferred until a font licence or an original font is chosen.
- 4.2 `develop` branch: not created. Feature branches are cut from `main`.
- 4.3 M09 merge: PR #10 merged into `main` (merge commit `47e4ba9`, head `b2c7306`) before UI work starts.
- 4.4 Window library: Win32 (Windows) and X11 (Linux), no new dependency. This is for UI-A03 only.
- 4.5 Visual verification: PNG snapshots only, until a display-equipped Windows or Linux runner is available.

## 5. Recommended next steps (after the decisions above)

- **UI-A02 Design system:** token layer (`theme/Tokens.hpp`), mapping from the current `Theme`, spacing and size tokens, colour and contrast tests, and a design document in `docs/ui/design-system.md`. No font change until decision 4.1 is made.
- **Before UI-A03:** fix the half-open hit-test edge, and add DPI scale to `Ui` (no visual change at 100 %).

## 6. Acceptance for UI-A01

- [x] Existing `av-ui` read and documented (section 1).
- [x] Gaps mapped to each brief section (section 2).
- [x] Technical debt and risks listed (section 3).
- [x] Decisions for the user listed (section 4).
- [x] No framework code rewritten.
- [ ] Tests for the audit itself: not applicable (documentation only).
- [ ] Windows and Linux build evidence for this branch: this branch changes only documentation. The last full build evidence is the M09 run (GCC 230/230, ASan+UBSan, TSan, Clang `-Werror`, cppcheck; see `docs/reports/M09-report.md`).

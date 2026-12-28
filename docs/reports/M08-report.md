# M08 Report: Professional Mixer (core, sends, meters, UI)

Branch: `feature/m08-mixer` (base: `main`, which contains M00–M07).

## Scope (agreed with the user)
Mixer core (strips, groups, aux buses, master), inserts, post-fader sends, meters, and a mixer
window built from av-ui widgets, with a PNG snapshot. Pan law: constant power (chosen by the user's
"do what is best" answer).

## Delivered (`frameworks/av-mixer`, depends on av-core, av-audio, av-dsp, av-ui)
- **Signal flow**: strip input → inserts (pre-fader, stereo, in place) → gain and pan → meter →
  post-fader sends → group or master. Groups → master. Aux returns → master. Master gain → output.
- **Strips**: up to 32. Gain 0..4 (smoothed over about 10 ms). Pan with constant-power law for mono
  inputs (centre −3 dB). Stereo inputs use balance. Mute, solo (if any strip is soloed, only soloed
  strips play), 4 insert slots, 2 aux sends, group assignment.
- **Groups** (up to 8), **aux buses** (2), **master** with gain and mute.
- **Meters**: per-strip post-fader peak and master peak, published as atomics for the UI thread.
- **Threading**: every parameter is a lock-free atomic (static_assert), so the UI thread can change
  values while the audio thread runs `process()`. Smoothed gains and pan are audio-thread state.
- **Real-time**: `process()` does not allocate. All buffers are created in `Mixer::create()`.
- **MixerView** (`av/mixer/MixerView.hpp`): one column per strip plus master, each with a label,
  pan slider, fader, mute and solo toggles, and a meter. Fader mapping: gain = 2·p², so unity sits at
  p ≈ 0.707. `sync_meters()` and `sync_controls()` update the widgets from the mixer.
- **App**: `audiovision --mixer-snapshot <file.png>` renders a four-strip demo with test tones.

## Limits and known gaps (not hidden)
- **Fader orientation**: av-ui's `Slider` is horizontal. The fader is therefore a horizontal bar
  stretched to 160 px tall, which does not look like a real vertical fader (see the snapshot). It works
  correctly, but a vertical slider option in av-ui is needed for a proper look. Not done in this milestone.
- **Toggle labels**: mute and solo are unlabelled toggles. Labels "M"/"S" need a text-capable toggle.
- **Sends** are not smoothed. A send level change applies at the next block.
- **Inserts** are non-owning pointers. The caller owns each insert and must keep it alive while it
  is assigned. Clearing an insert takes effect at the next block. Freeing an insert while the audio
  thread can still reach it is the caller's responsibility until the M09 effect framework exists.
- **No pre-fader sends, no panning per aux, no stereo-width control, no plugin hosting** (M11).
- **Group meters** are not published (only strip and master).
- **Fader law**: gain = 2·p² (not dB-based). A dB fader law is a later refinement.

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: **204/204** pass (186 at M07, plus 18 mixer and UI tests).
- Clang (`clang++-zig`, `-Werror`): 204/204.
- ASan+UBSan: 204/204, no reports. ThreadSanitizer: 204/204, no data-race reports.
- Zero heap allocations in `Mixer::process` over 32 blocks with inserts, a group and a send (`RealtimeTests.cpp`).
- `av-check` (clang-format, cppcheck, configure, build, ctest): exit 0.
- cppcheck on `frameworks/av-mixer/src`: 2.22.0 clean; 2.17.1 with `--check-level=exhaustive` exit 0; 2.3.x default exit 0.
- Visual check: `docs/reports/M08-mixer-snapshot.png`. Meter levels follow the test signals (Drums hot,
  Bass and Keys lower, Lead muted so its meter is empty). The fader layout limitation above is visible.

## Problems found during this milestone
- `MixerView` laid out each column before the root row set its bounds, so no widget could be
  clicked. Fixed by laying out the columns after the row.
- A test expected the meter peak to reset to zero. It decays by design (0.9999 per sample). Test fixed.
- A test aimed exactly at a slider's right edge. Bounds are half-open, so the test now aims just inside.
- Clang `-Werror` caught an unused `sample_rate_` member. Removed.

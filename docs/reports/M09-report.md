# M09 Report: Built-in Effects and Vertical Faders

Branch: `feature/m09-effects` (from `main` d4af0c9). Scope agreed on 2026-12-28: gain, 4-band parametric EQ, lowpass/highpass filter, delay, and the M08 vertical fader fix. Compressor, limiter, reverb and chorus are deferred to later milestones.

## What was built

| Area | Change |
|---|---|
| `av-dsp` | RBJ low and high shelf in `Biquad`. `Biquad::Coefficients` value type with `coefficients()` and `set_coefficients()`. Non-finite designs are rejected. Shelf slope must be in (0, 1]. Gains must be within ±60 dB. |
| `av-ui` | `Slider` takes `Orientation` (Horizontal by default, or Vertical). Drag works on both. |
| `av-mixer` | Faders are vertical. Fixes the M08 horizontal-fader limit. |
| `av-fx` (new) | `GainEffect`, `EqEffect` (4 bands: peak, low shelf, high shelf), `FilterEffect` (lowpass, highpass), `DelayEffect`. Each is an `av::mixer::Insert`. |

## Review remediation (PR #10 review, 2026-12-28)

| Review item | Result |
|---|---|
| P1 DelayEffect constructor validation | Constructor throws `std::invalid_argument` for sample rate outside 8000..384000 Hz, or for `max_ms` that is not finite or is outside 1..2000 ms. Before, NaN reached a float-to-integer cast (undefined behaviour). Test: `DelayEffect rejects invalid sample rates and maximum delays by throwing`. |
| P1 Coefficients computed on the audio thread | All coefficient design now runs on the control thread in the setters. The result is published through a triple-buffer slot (`detail::LatestValue`): lock-free, with no blocking on either side. `process()` does no `sin`, `cos`, or `pow`. |
| P1 EQ/filter parameter changes | Each coefficient change crossfades over 10 ms (`detail::CrossfadeBiquad`). If a second change arrives during a crossfade, the new fade starts from the last audible sample, so the output stays continuous. Test: `Filter cutoff and Q changes during playback stay finite and continuous`. |
| P1 Half-applied band changes | Removed. A band's type, frequency, Q and gain are designed together and published as one snapshot. |
| P2 Biquad validation | Shelf slope (0, 1]. Gain ±60 dB. Non-finite coefficients rejected. Tests: `Biquad rejects shelf slope above 1 and gains beyond 60 dB...`, `Biquad accepts extreme valid designs...`, `Biquad set_coefficients rejects non-finite values...`. |
| P2 GainEffect `pow()` per block | dB-to-linear is computed once in `set_gain_db()`. `process()` only loads the value. The 10 ms smoothing is kept. |
| P2 Reset thread ownership | `reset()` on every effect only sets an atomic flag. The audio thread clears state at the start of its next block. It can be called from any thread. Test: `Reset from another thread clears delay and filter state on the next block`. |
| Threading contract | Documented in `Effects.hpp`. Setters serialise on a control mutex that the audio thread never takes. |

## Verification (actual runs, this sandbox)

| Check | Result |
|---|---|
| `av-check` (format, cppcheck 2.22.0, configure, build, ctest) | exit 0 |
| GCC Debug unit tests | 230/230 passed, 0 failed |
| ASan + UBSan unit tests | 230/230 passed, exit 0, no sanitizer reports |
| TSan unit tests | 230/230 passed, exit 0, no sanitizer reports |
| Clang (`clang++-zig`) with `-Werror` | 230/230 passed, exit 0 |
| cppcheck 2.3-1 (CI-era version), `frameworks/av-fx`, `av-dsp`, tests | exit 0 |
| cppcheck 2.17.1 `--check-level=exhaustive` on `av-fx`, `av-dsp`, `av-mixer` | exit 0 |
| Real-time no-allocation test (effects in `process()`) | passes in the GCC run above |

Not run here: Windows MSVC (CI only). cppcheck 2.17.1 with default check level reports an information note on `Effects.cpp` (`normalCheckLevelMaxBranches`) and exits 1. That is a note, not a defect. It is the same behaviour noted for M08.

## Known limits and remaining risk

- **Delay time changes are not smoothed.** Changing the delay time while audio plays can cause a click or a pitch jump. Smoothing this needs a fractional-delay read, which is future work.
- **Crossfade check is not mutation-tested.** The `Filter cutoff and Q changes...` test shows that the offset-continuity code passes. I did not temporarily remove the offset to confirm that the test would fail without it.
- **Crossfade is linear, over 10 ms.** Changes that happen faster than that are handled by the offset, but the output is a blend of two filters and not a single filter.
- **Control-side mutex.** Setters from several control threads serialise on a mutex. It is never taken on the audio thread. The mutex can be contended only if the UI makes many changes at once.
- **Shelf Q is now strict.** Shelves accept only 0.1..1 (previously values above 1 were clamped silently). Peak Q stays 0.1..18.
- **No parameter smoothing for EQ gain or filter cutoff beyond the 10 ms crossfade.** Very slow automation sweeps are stepped every 10 ms.
- **Windows MSVC build**: pending CI on PR #10. Not verified locally.
- **Earlier limits still apply** (from M08): unlabelled M/S toggles, unsmoothed sends, non-owning insert pointers, no group meters, no pre-fader sends, no plugin hosting.

## Files changed

- `frameworks/av-dsp/include/av/dsp/Biquad.hpp`, `frameworks/av-dsp/src/Biquad.cpp`
- `frameworks/av-fx/include/av/fx/Effects.hpp`, `frameworks/av-fx/src/Effects.cpp`, `frameworks/av-fx/CMakeLists.txt`
- `frameworks/av-ui/include/av/ui/Widgets.hpp`, `frameworks/av-ui/src/Widgets.cpp`
- `frameworks/av-mixer/src/MixerView.cpp`
- `tests/unit/dsp/DspTests.cpp`, `tests/unit/fx/FxTests.cpp`, `tests/unit/ui/UiTests.cpp`, `tests/unit/mixer/MixerViewTests.cpp`, `tests/unit/audio/RealtimeTests.cpp`, `tests/unit/CMakeLists.txt`
- `CMakeLists.txt`, `.github/workflows/quality.yml`
- `docs/reports/M09-report.md` (this file)

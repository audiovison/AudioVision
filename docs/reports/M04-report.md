# M04 Report: DSP Framework

Branch: `feature/m04-dsp-framework` (base: `feature/m03-audio-engine`).

## Scope
The roadmap gives M04 only as "DSP Framework". This milestone covers the building blocks that later milestones need. The scope is an assumption and can be revised in review.

- `Decibels.hpp`: dB and linear gain conversion. Silence maps to -infinity dB.
- `SmoothedValue`: linear parameter ramps so gain or frequency changes do not click.
- `Biquad`: second-order IIR (Direct Form I) with RBJ cookbook lowpass, highpass and peak filters. Invalid parameters are ignored.
- `DelayLine`: fixed-length ring buffer, storage allocated once, reads clamped to the maximum delay.
- `LevelMeter`: peak (with decay) and RMS.

The framework has no device, window or threading dependency. It only depends on `av-core`. No new third-party libraries were added.

## Real-time safety
`Biquad::process`, `DelayLine::push/read`, `LevelMeter::process` and `SmoothedValue::next` do not allocate. This is checked by a counting `operator new` test (`RealtimeTests.cpp`).

## Review fixes (second pass)
- `DelayLine`: constructor throws `std::length_error` when `max_delay + 1` would overflow.
- `LevelMeter`: `peak_decay` clamped to [0, 1]; NaN uses `kDefaultPeakDecay`.
- `LevelMeter`: RMS window documented as cumulative since `reset()`, with a test.
- `Biquad`: non-finite sample rate, frequency, Q or `gain_db` is ignored.
- `gain_to_db`: positive subnormal gains now return a finite dB value (about -897 dB for the smallest). Only zero, negative and NaN map to -infinity. The logarithm argument is clamped with `std::max` to the smallest subnormal. This was needed because the Ubuntu 24.04 cppcheck used in CI flagged `invalidFunctionArg` on the earlier guard form, which local cppcheck 2.22 did not report.
- CI cppcheck check: the fixed code passes cppcheck 2.3 and 2.22 locally. cppcheck 2.17.1 exits 1 only on the informational `normalCheckLevelMaxBranches` message, which is not a finding. The exact CI version (Ubuntu 24.04 apt) could not be run here.

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: 101/101 pass (83 at M03, plus 18 DSP tests).
- ASan+UBSan (`-fno-sanitize-recover=all`): 101/101, no reports.
- ThreadSanitizer: 101/101, no reports.
- `av-check` (format, cppcheck with av-dsp includes, build, ctest): passes.

## Issues found during this milestone
- `gain_to_db` triggered cppcheck `invalidFunctionArg` for `log10`. The argument is now clamped to the smallest normal float before the logarithm, and silence is handled explicitly.
- A test read past the end of a single `float` (`process(&x, 10)`). Found by a failing check, fixed with a real 10-sample array.

## Known limits
- Biquad coefficients are double precision but state is double too. No SIMD.
- `LevelMeter` peak decay is per sample and not time-based.
- No oversampling, no interpolation for fractional delays.

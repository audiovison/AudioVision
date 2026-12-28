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

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: 96/96 pass (M03 had 83, so +13 DSP tests).
- ASan+UBSan (`-fno-sanitize-recover=all`): 96/96, no reports.
- ThreadSanitizer: 96/96, no reports.
- `av-check` (format, cppcheck with av-dsp includes, build, ctest): passes.

## Issues found during this milestone
- `gain_to_db` triggered cppcheck `invalidFunctionArg` for `log10`. The argument is now clamped to the smallest normal float before the logarithm, and silence is handled explicitly.
- A test read past the end of a single `float` (`process(&x, 10)`). Found by a failing check, fixed with a real 10-sample array.

## Known limits
- Biquad coefficients are double precision but state is double too. No SIMD.
- `LevelMeter` peak decay is per sample and not time-based.
- No oversampling, no interpolation for fractional delays.

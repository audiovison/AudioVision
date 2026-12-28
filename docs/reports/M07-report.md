# M07 Report: DAW Arrangement (model and playback)

Branch: `feature/m07-arrangement` (base: `main`, which contains M00–M06).

## Scope (agreed with the user)
Arrangement model, playback through the M03 engine, and WAV read/write. Editing operations
(move, split, trim, copy, undo/redo) and the timeline UI are not in this milestone.

## Delivered (`frameworks/av-arrange`, depends on av-core and av-audio)
- **Timeline helpers** (`Timeline.hpp`): tempo validation (20..400 BPM), time-signature validation,
  beats ↔ frames, and 1-based bar/beat positions. Beats are quarter notes; the denominator sets the
  beat unit, so 6/8 counts eighth-note beats.
- **Arrangement model** (`Arrangement.hpp`): sample rate, tempo, time signature, audio assets
  (in-memory, Float32 interleaved), tracks (name, gain, mute, solo) and clips (asset, timeline start,
  source offset, length, gain). All ids are 1-based and never reused. Every mutator validates its
  input and returns a `Result` or `Status`.
- **Player** (`ArrangementPlayer`): an `AudioProcessor`. `load()` runs on the control thread and copies
  the audible clips into a preallocated list. `process()` sums clips at their exact frames, with no
  heap allocation. Mute and solo rules: a muted track is silent; if any track is soloed, only soloed
  tracks play. Effective gain is track gain times clip gain. Mono assets are copied to every output
  channel. Otherwise output channel c reads asset channel min(c, channels − 1). Transport stopped
  gives silence.
- **WAV** (`Wav.hpp`): read PCM 8/16/24/32-bit and 32-bit float, including WAVE_FORMAT_EXTENSIBLE.
  Unknown chunks are skipped and odd chunk sizes are padded. Write 16-bit PCM (clipped) or 32-bit
  float. File helpers are capped at 1 GiB and use blocking I/O (control thread only).

## Not delivered
- Editing operations and undo/redo: out of scope for this milestone.
- Timeline UI: out of scope.
- Sample-rate conversion: an asset must match the arrangement rate (checked on `add_asset`).
- Cross-thread editing: an Arrangement must not be edited while a player processes from it. Edits
  take effect at the next `load()`. A live-edit path (command queue) is a later milestone.
- Compressed formats (FLAC, Ogg, MP3): WAV only.

## Real-time separation
Clip data is immutable once loaded. The audio thread reads only the player's preallocated voice list
and the shared, immutable sample buffers. It never touches the Arrangement.

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: **186/186** pass (158 at M06, plus 28 new arrangement, player, WAV and
  timeline tests). Clang (`clang++-zig`, `-Werror`): 186/186.
- ASan+UBSan: 186/186, no reports. ThreadSanitizer: 186/186, no reports.
- Zero heap allocations in `ArrangementPlayer::process` over 32 blocks (`RealtimeTests.cpp`).
- `av-check` (clang-format, cppcheck, configure, build, ctest): exit 0.
- cppcheck on `frameworks/av-arrange/src`: clean with 2.22.0. With 2.17.1 the default run exits 1
  only because of `normalCheckLevelMaxBranches` information notes (the same notes appear on
  `av-midi`). With `--check-level=exhaustive` it exits 0 with no messages. 2.3.x: exit 0.

## Problems found during this milestone
- Several test expectations were wrong (a 10-sample stereo asset is valid; a 3-channel asset is valid;
  a clip ending at frame 15 covers frame 15; a 4096-frame clip needed 8192 stereo samples). The code
  was right in each case and the tests were corrected.
- A test called `Result::error()` on a success, which throws `std::logic_error`. Fixed in the test.

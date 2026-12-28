# M01 — AV Core Framework report

Branch: `feature/m01-av-core`, stacked on `feature/m00-project-foundation` (PR #1). Base for the M01 pull request is the M00 branch until M00 is merged.

## 1. Executive summary

M01 adds the reusable infrastructure every later framework depends on: error handling, aligned
memory for audio buffers, a lock-free single-producer/single-consumer queue for the UI-to-audio
hand-off, thread naming and a manual-reset event, a synchronous signal/slot mechanism, a typed
configuration parser, and a stopwatch. Everything is unit tested. The tests were run under GCC,
Clang, ThreadSanitizer and AddressSanitizer+UBSan.

## 2. Implemented features

| Component | Header / source | What it provides |
| --- | --- | --- |
| Result and Status | `Result.hpp`, `Result.cpp` | `Result<T>` (value or `Error`), `Status`, `ErrorCode` with stable names |
| Aligned memory | `Memory.hpp`, `Memory.cpp` | `allocate_aligned`/`free_aligned`, move-only `AlignedBuffer<T>` (default 64-byte alignment, zero-initialised) |
| SPSC queue | `SpscQueue.hpp` | Lock-free ring buffer; `try_push`/`try_pop` never allocate, block or throw; producer and consumer indices on separate cache lines |
| Signals | `Events.hpp` | `Signal<Args...>` with `connect`, `disconnect`, `connect_scoped` (RAII), thread-safe `emit` |
| Configuration | `Config.hpp`, `Config.cpp` | INI-like parser with sections, comments and quoted values; typed getters (string, int64, double, bool); all-or-nothing parsing |
| Threading | `Threading.hpp`, `Threading.cpp` | `set_current_thread_name` (Linux), `ManualResetEvent` |
| Timing | `Stopwatch.hpp` | Monotonic stopwatch |
| Logging (M00) | `Log.hpp`, `Log.cpp` | Unchanged |

## 3. Architecture changes

- `av::core` now exposes the Result/Error convention: recoverable failures on setup and control paths return `Result`/`Status`. Audio-thread code must not use it for reporting.
- `Threads::Threads` is a public dependency of `av_core` (needed by the event and queue code).
- Rule recorded: `AlignedBuffer` and `SpscQueue` allocate in their constructors only. Audio code must create them during setup.

## 4. Files created

- `frameworks/av-core/include/av/core/{Result,Memory,SpscQueue,Events,Config,Threading,Stopwatch}.hpp`
- `frameworks/av-core/src/{Result,Memory,Config,Threading}.cpp`
- `tests/unit/core/{ResultTests,MemoryTests,SpscQueueTests,EventsTests,ConfigTests,ThreadingTests}.cpp`
- `docs/reports/M01-report.md`

## 5. Files modified

- `frameworks/av-core/CMakeLists.txt`, `tests/unit/CMakeLists.txt`, `docs/roadmap.md`, `docs/architecture/overview.md`.

## 6. Dependencies added

None. The standard library and the platform thread library (`Threads::Threads`) only.

## 7. Tests executed

Unit test suite (`av_unit_tests`): **42 tests** covering Logger (M00, 3), Version (M00, 2), Result (7), Memory (7), SpscQueue (4, including a 200,000-item two-thread transfer), Events (4), Config (9), Threading and Stopwatch (5).

## 8. Test results

| Configuration | Result |
| --- | --- |
| GCC 14.2 Debug, `-Werror`, all warnings | 42/42 pass |
| GCC 14.2 Release | 42/42 pass |
| Clang 22.1.8 Debug, `-Werror` | 42/42 pass |
| ThreadSanitizer (GCC, `-fsanitize=thread`) | 42/42 pass, 0 reported data races |
| AddressSanitizer + UBSan (GCC, `-fno-sanitize-recover=all`) | 42/42 pass, 0 reports |
| Mutation check (deliberately wrong expected value) | Suite fails with exit code 1, then passes after restore |
| clang-format 23.1.8 `--dry-run --Werror` | Pass |
| cppcheck 2.22.0 (warning, performance, portability) | Pass (two uninitialised-member findings fixed) |

## 9. Build results

- Linux GCC Debug and Release build with zero warnings.
- Clang 22 Debug build with zero warnings.
- Windows MSVC: not built locally. CI on PR #1 builds M00; M01 CI results are recorded on this branch's pull request.

## 10. Performance results

Not measured yet. The SPSC queue was only exercised for correctness (200,000 items, in order). Throughput and latency baselines belong to M03 (audio engine) and M16 (performance).

## 11. Known issues

- `set_current_thread_name` is implemented for Linux only. Windows returns `false` until M02.
- `AlignedBuffer` and `allocate_aligned` on Windows use `_aligned_malloc`/`_aligned_free`. This code path is compiled only on Windows and has not been run locally.
- `Signal::emit` allocates (it copies the slot list). It is for control and UI events only and must not be used on the audio thread. Documented in the header.
- `Logger` is still not real-time safe (documented in M00).
- The configuration parser has no escape sequences and no multi-line values. These are not needed yet.

## 12. Security findings

- The configuration parser rejects malformed input with a line number and does not partially apply changes. It has not been fuzzed. Fuzzing is planned for M16.
- Files are read in full into memory with no size limit. A size cap is needed before user-supplied project or config files are opened (M07).

## 13. GitHub commits and pull requests

Branch `feature/m01-av-core`. See the pull request for the commit list.

## 14. Remaining tasks

- Windows build and test run on CI (MSVC) for this branch.
- Review of the real-time rules for `AlignedBuffer` and `SpscQueue` by the architecture review.
- Fuzzing of the configuration parser (M16).

## 15. Next milestone recommendation

M02 — Audio Device Framework: backend interface, device discovery and selection, and the Linux backend (PipeWire/JACK/ALSA). Windows WASAPI backend after the interface is reviewed.

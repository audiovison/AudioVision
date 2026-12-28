# M02 — Audio Device Framework report

Branch: `feature/m02-audio-device`, stacked on `feature/m01-av-core` (PR #2). PR #1 (M00) is the base of PR #2.

## 1. Executive summary

M02 adds the device layer that the audio engine (M03) will use: the common types, a backend
interface, device discovery across backends, device selection, and parameter negotiation. Two
backends are implemented. The **Null** backend is always available. The **ALSA** backend is
the Linux hardware path. ALSA was tested with its built-in `null` PCM device, because this
environment has no sound hardware. The **WASAPI** backend for Windows is **not implemented**
yet. It needs a Windows host to build and test it properly.

## 2. Implemented features

- `av::audio` types: `StreamConfig`, `DeviceInfo`, `Direction`, `SampleFormat`, and `validate()` with the ranges from the architecture plan (8–384 kHz, 1–32 channels, 32–2048 frame buffers).
- `AudioBackend` and `AudioDevice` interfaces, with control-thread threading rules.
- `NullBackend`: one silent device that accepts every valid configuration exactly.
- `AlsaBackend` (Linux, when alsa-lib headers are found):
  - enumeration with `snd_device_name_hint`, including direction (`IOID`) and channel probing;
  - opening with format, channels, rate, period and buffer negotiation, and reading back what the device accepted;
  - error mapping (`ENOENT` → `NotFound`, `EBUSY`/`EACCES` → `InvalidState`, `EINVAL` → `Unsupported`);
  - hardware parameter containers allocated on the heap with RAII (no `alloca`).
- `DeviceManager`: multi-backend enumeration (a failing backend is logged and skipped), open by backend and id, `open_default`, and `create_platform_backends()`.
- Application: `audiovision --list-devices`.
- Documentation: `docs/audio/device-framework.md`.

## 3. Architecture changes

- New framework `frameworks/av-audio` (`AudioVision::Audio`). It depends only on `av-core`.
- ALSA is optional and detected at configure time (`AV_ENABLE_ALSA`, default ON on Linux). Without the headers, the build uses the Null backend only.
- Third-party C headers (alsa-lib) are added as `SYSTEM` includes so the strict project warnings do not apply to them.
- `.clang-format` now uses `PointerAlignment: Left` (matches the code style).

## 4. Files created

- `frameworks/av-audio/CMakeLists.txt`
- `frameworks/av-audio/include/av/audio/{AudioTypes,AudioBackend,NullBackend,AlsaBackend,DeviceManager}.hpp`
- `frameworks/av-audio/src/{AudioTypes,NullBackend,AlsaBackend,DeviceManager}.cpp`
- `tests/unit/audio/{AudioTypesTests,NullBackendTests,DeviceManagerTests,AlsaBackendTests}.cpp`
- `docs/audio/device-framework.md`, `docs/reports/M02-report.md`

## 5. Files modified

- `CMakeLists.txt`, `tests/unit/CMakeLists.txt`, `applications/audiovision/{CMakeLists.txt,src/main.cpp}`
- `.github/workflows/linux-build.yml` (installs `libasound2-dev`), `.github/workflows/quality.yml` (cppcheck covers av-audio)
- `docs/roadmap.md`, `docs/architecture/overview.md`

## 6. Dependencies added

- **alsa-lib** (LGPL-2.1-or-later), linked dynamically on Linux when present. Development headers: `libasound2-dev` on CI. Documented in `docs/dependencies.md` (update in the M02 PR).

## 7. Tests executed

Unit suite: **66 tests**. New in M02: 22 (types 7, Null backend 5, device manager 7, ALSA 4 — the ALSA tests are compiled only when ALSA is found).

## 8. Test results

| Configuration | Result |
| --- | --- |
| GCC 14.2 Debug, `-Werror`, ALSA ON | 66/66 pass, 0 warnings |
| GCC 14.2 Debug, ALSA OFF (`-DAV_ENABLE_ALSA=OFF`) | 62/62 pass (ALSA tests compiled out) |
| Clang 22.1.8 Debug, `-Werror`, ALSA ON | 66/66 pass, 0 warnings |
| AddressSanitizer + UBSan (GCC, ALSA ON) | 66/66 pass, 0 reports (no ALSA handle leaks) |
| clang-format 23.1.8 `--Werror` | Pass |
| cppcheck 2.22.0 (own code, without the ALSA header path that CI does not have) | Pass |
| `audiovision --list-devices` (this machine) | Lists `[ALSA] null` and `[Null] null (default)` |

## 9. Build results

- Linux GCC and Clang builds (ALSA ON and OFF) with zero warnings.
- Windows MSVC: CI on PR #3 (see the pull request). `av-audio` builds without ALSA on Windows.

## 10. Performance results

Not applicable in M02. No audio is streamed. Measured latency and throughput come with M03.

## 11. Known issues and gaps

- **WASAPI backend is not implemented.** On Windows, `create_platform_backends()` returns only the Null backend, so the app lists no real devices there. This is the largest remaining M02 gap.
- **PipeWire and JACK are not implemented.** On a PipeWire desktop, ALSA sees PipeWire's compatibility devices, which is enough for now.
- ALSA enumeration opens every hinted device briefly to read its channel count. This can take a moment on machines with many devices.
- ALSA `open()` allocates. It is a control-thread operation only.
- No device hot-plug notifications (M03).
- The ALSA negotiation uses 4 periods for the buffer. Configurable periods come with M03.

## 12. Security findings

- Device ids passed to `open()` are opened as ALSA PCM names. ALSA interprets plugin names such as `plug:` and `file:`. This is acceptable for now because the id comes from the device list or from the user. Restrict the id source when project files start to store device ids (M07).

## 13. GitHub commits and pull requests

Branch `feature/m02-audio-device`. Pull request #3 (base: `feature/m01-av-core`).

## 14. Remaining tasks

- WASAPI backend (Windows): design, implementation, and tests on a Windows host.
- PipeWire and JACK backends (Linux).
- Architecture review of the device interface before M03 builds on it.

## 15. Next milestone recommendation

M03 — Audio Engine Alpha: a real-time callback on top of this device layer (playback and recording through ALSA, the transport, and the real-time-safe buffer path already provided by `SpscQueue` and `AlignedBuffer`).

## Accepted with a known gap: Windows WASAPI
Decision (review of PR #3): M02 is accepted with the Windows audio backend deferred. Windows currently
lists only the Null backend. The WASAPI backend is tracked as follow-up work (planned for a later milestone)
and must be implemented and verified on a Windows host or CI runner before Windows audio is considered supported.
This sandbox cannot build or run WASAPI, so no WASAPI result is claimed here.

# M03 Report: Audio Engine Alpha

Branch: `feature/m03-audio-engine` (base: `feature/m02-audio-device`).

## Scope delivered
- `AudioEngine`: one real-time thread runs apply-commands, render or capture one period, then block I/O on the device. Output and input directions are supported.
- Transport: `Play`, `Stop`, `Rewind` commands through a bounded SPSC queue. The position advances only while playing.
- Stats: cycles, frames delivered, xruns (recovered underruns and overruns), longest cycle time, failure flag.
- Device layer: `write_interleaved` / `read_interleaved` with `IoResult` (frames, xrun, failed). Null backend is silent. ALSA recovers from `EPIPE` with `snd_pcm_prepare`.
- Processors: `ToneGenerator` (playback) and `CaptureBuffer` (capture, preallocated, reports overflow).
- Start rejects non-Float32 devices. All buffers are allocated in `start()`.

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`, ALSA ON: 83/83 pass. 15 repeated runs: 0 failures.
- ThreadSanitizer (`-fsanitize=thread`, `-Werror`): 83/83 pass, 0 warnings. 5 repeated runs clean.
- ASan+UBSan (`-fno-sanitize-recover=all`, `-Werror`): 83/83 pass, no reports.
- `av-check` (format, cppcheck, build, ctest) passes.
- ALSA `null` PCM: engine playback test runs with 0 xruns and 0 failures.
- Real-time rule: `ToneGenerator::process` and `CaptureBuffer::process` are checked for zero heap allocations with a counting `operator new` (RealtimeTests.cpp).

## Known limits
- No real audio hardware or PipeWire/JACK in this environment. ALSA is tested only on the `null` PCM, so real xrun behaviour and latency are unmeasured.
- Fixed buffer size (`buffer_frames` from the negotiated config). No adaptive buffering.
- Input and output run as separate engines. There is no duplex engine yet.
- The ALSA-OFF configuration was not rebuilt for M03 in this run.
- Engine has no stop-on-device-failure notification to the control thread beyond `EngineStats::failed`.

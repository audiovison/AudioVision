# M05 Report: AV MIDI Framework

Branch: `feature/m05-midi` (base: `main`, which contains M00–M04).

## Delivered (`frameworks/av-midi`, depends only on av-core)
- **Messages** (`MidiMessage.hpp`): MIDI 1.0 channel, system common and real-time messages. Factories for note on/off, control change, pitch bend (14-bit) and real-time bytes. Data bytes are always 7-bit. Note on with velocity 0 is a note off.
- **Byte parser** (`MidiParser`): running status, real-time bytes inside messages, SysEx skipped, undefined status bytes (0xF4, 0xF5, 0xF9, 0xFD) handled, stray data counted in `dropped_bytes()`. `feed()` does not allocate.
- **Event representation** (`TimedMidiEvent`, `MidiEventSink`): a sink interface that receives messages at a sample offset inside a block. This is the integration point for instruments (M10).
- **Scheduler** (`MidiEventScheduler`): control thread pushes timed events into an SPSC queue (`av-core`). The audio thread delivers each event at its sample offset within the block, carries events for later blocks over, and delivers overdue events at offset 0 (counted as late). Out-of-order pushes are rejected.
- **MIDI clock** (`MidiClockGenerator`): 24 pulses per quarter note, with start (0xFA) and stop (0xFC). Fractional sample timing keeps the tempo exact over time.
- **Standard MIDI Files** (`parse_smf`, `write_smf`): format 0 and 1, ticks-per-quarter timing, running status, SysEx and unknown chunks skipped, meta events kept. Limits on file size, tracks, events and meta length. SMPTE timing and format 2 return `Unsupported`.

## Integration with M03 and M04
`MidiIntegrationTests.cpp` drives a gate voice from MIDI bytes through the scheduler. The voice is an `av::audio::AudioProcessor` (M03) and its gain ramp is an `av::dsp::SmoothedValue` (M04). The test checks the exact sample of note on and note off across blocks that do not line up with the events, and that the ramp is smooth. The gate voice is test code only. Real instruments come in M10.

## Not delivered (scope decision)
- **Device discovery and I/O** (ALSA sequencer, CoreMIDI, WinMM/WinRT MIDI): not implemented. This sandbox has no `/dev/snd` and no sequencer, so device code could not be exercised. Device backends belong in a later milestone with real hardware or CI runners.
- **MIDI clock sync** (receiving and following an external clock): only generation exists.
- **SMF writer** does not use running status (valid, larger output). Tempo maps and time signatures are kept as raw meta events only.

## Test results (execution evidence)
- GCC 14.2 Debug, `-Werror`: **131/131** pass (96 at M04, plus 35 MIDI tests). 10 repeated runs: 0 failures.
- ASan+UBSan (`-fno-sanitize-recover=all`): 131/131, no reports.
- ThreadSanitizer: 131/131, no reports.
- `av-check` (format, cppcheck with av-midi includes, build, ctest): passes.
- Real-time check: `MidiParser::feed_all` and `MidiEventScheduler::process` perform zero heap allocations on the audio path (`RealtimeTests.cpp`).

## Problems found during this milestone
- Factories used `&` masks that produced `int` and failed `-Wconversion` under `-Werror`. Fixed with a `data7()` helper.
- A running-status bug in the SMF parser (a data byte after a status-less message) and undefined system bytes 0xF4/0xF5 being treated as messages. Both fixed.
- Three test expectations were wrong (end-of-track meta counted, a wrong track length in a hand-written file, and the dropped-byte count after reset). The implementation was correct in each case, so the tests were corrected.
- cppcheck `uninitMemberVarNoCtor` in a test struct. Fixed with default initialisers.

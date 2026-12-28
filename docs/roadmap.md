# AudioVision roadmap

Milestones are independently testable and each produces a documented deliverable.
Release gates are proposals, not delivery-date promises.

| Milestone | Name | Status |
| --- | --- | --- |
| M00 | Project Foundation | Complete on PR #1 (pending review) |
| M01 | AV Core Framework | Implemented (PR #2, stacked on PR #1) |
| M02 | Audio Device Framework | Complete on PR #3 (stacked on M01). Linux ALSA and Null backends. Windows WASAPI deferred as a tracked gap. |
| M03 | Audio Engine Alpha | Planned |
| M04 | DSP Framework | Complete (PR #5) |
| M05 | MIDI Framework | Complete on branch feature/m05-midi (messages, parser, scheduler, clock, SMF). Device I/O deferred. |
| M06 | Custom UI Framework | Complete on branch feature/m06-ui-framework (software toolkit, widgets, layout, PNG snapshots and original 5x7 text rendering). Window, GPU and keyboard input deferred. |
| M07 | DAW Arrangement | Complete on branch feature/m07-arrangement (arrangement model, playback through the engine, WAV read/write). Editing and timeline UI deferred. |
| M08 | Professional Mixer | Complete on branch feature/m08-mixer (strips, groups, aux sends, inserts, meters, UI). Fader is horizontal for now; vertical fader and M/S labels deferred. |
| M09 | Built-in Effects | Planned |
| M10 | Built-in Instruments | Planned |
| M11 | VST3 Plugin Hosting | Planned |
| M12 | AV Native SDK | Planned |
| M13 | Advanced Studio Features | Planned |
| M14 | Mastering and Export | Planned |
| M15 | Cross-platform Integration | Planned |
| M16 | Performance and Stability | Planned |
| M17 | Professional v1.0.0 Release | Planned |

## Release gates

| Release | Milestones | Outcome |
| --- | --- | --- |
| 0.1.0 | M00–M03 | Audio engine prototype |
| 0.2.0 | M04–M06 | DSP and UI foundations |
| 0.3.0 | M07–M08 | Working DAW and mixer |
| 0.4.0 | M09–M10 | Instruments and effects |
| 0.5.0 | M11–M12 | Plugin ecosystem |
| 0.8.0 | M13–M14 | Advanced production and mastering |
| 0.9.0 | M15–M16 | Release candidate preparation |
| 1.0.0 | M17 | Stable professional foundation |

## M00 exit criteria

1. Windows x64 and Linux x64 both configure, build and run tests from a clean checkout.
2. Architecture overview, engineering standards, real-time rules and dependency audit are committed.
3. CI workflows exist for Windows build, Linux build (GCC and Clang), formatting and security checks.
4. Build and test evidence is recorded in the milestone report (see below).

## M00 evidence

Recorded in [docs/reports/M00-report.md](reports/M00-report.md) once the build has been executed.

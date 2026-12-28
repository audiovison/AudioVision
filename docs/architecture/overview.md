# Architecture overview

AudioVision is built from independent frameworks. The application composes them;
frameworks never depend on the application.

```mermaid
flowchart TB
    UI["AV UI (M06)"]
    APP["applications/audiovision"]
    SESSION["AV Project (M07+)"]
    ENGINE["AV Audio Engine (M03)"]
    MIDI["AV MIDI (M05)"]
    DSP["AV DSP (M04)"]
    MIX["AV Mixer (M08)"]
    PLUGIN["AV Plugin Host (M11)"]
    DRIVER["Audio device backends (M02)"]
    CORE["AV Core (M01)"]

    UI --> APP
    APP --> SESSION
    APP --> ENGINE
    APP --> MIDI
    ENGINE --> DSP
    ENGINE --> MIX
    MIX --> PLUGIN
    ENGINE --> DRIVER
    DSP --> CORE
    ENGINE --> CORE
    MIDI --> CORE
    SESSION --> CORE
```

## Principles

1. **Engine independent of GUI.** The real-time engine never waits on UI state.
2. **DSP independent of application.** DSP code is testable without a window or device.
3. **Platform code behind interfaces.** WASAPI/ASIO, PipeWire/JACK/ALSA and D3D/Vulkan live under `platform/` and are selected at runtime through interfaces.
4. **Versioned project format.** Serialization carries an explicit version from the first release.
5. **Explicit ownership.** No hidden global mutable state except the documented logger and version constants.

## M00 implemented modules

| Module | Location | State |
| --- | --- | --- |
| AV Core (logging, version, Result/Error, aligned memory, SPSC queue, signals, config, threading utilities, stopwatch) | `frameworks/av-core` | Implemented in M01, tested |
| AV Audio device framework (types, backends, device manager) | `frameworks/av-audio` | Implemented in M02: Null and ALSA backends. WASAPI planned. |
| Application shell | `applications/audiovision` | Implemented (`--version`, `--list-devices`) |
| All other modules | `frameworks/`, `engine/`, `modules/`, `plugins/`, `platform/` | Planned, placeholders only |

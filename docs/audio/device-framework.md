# Audio device framework (M02)

Module: `frameworks/av-audio` (namespace `av::audio`). Depends only on `av-core`.

## Concepts

| Type | Role |
| --- | --- |
| `StreamConfig` | Sample rate, channel count, buffer size (in frames) and sample format. Used both as a request and as the negotiated result. |
| `DeviceInfo` | What a backend reports for one device: id, name, default flag, output and input channel limits. |
| `AudioBackend` | One platform API (ALSA, WASAPI, Null). Enumerates devices and opens them. |
| `AudioDevice` | An opened device. Reports the negotiated `StreamConfig`. Closes on destruction. |
| `DeviceManager` | Holds the backends. Enumerates across all of them and opens devices by backend and id, or the default device. |

## Supported ranges

| Parameter | Range |
| --- | --- |
| Sample rate | 8000 – 384000 Hz |
| Channels | 1 – 32 |
| Buffer size | 32 – 2048 frames |
| Sample formats | Float32, Int16, Int32 |

`validate()` checks these ranges. `DeviceManager::open` and `open_default` validate before they call a backend.

## Negotiation

A backend may accept a value that differs from the request, for example a sample rate
that is the nearest one the hardware supports. The caller must read `AudioDevice::config()`
and compare it with the request. A mismatch is not an error by itself.

## Backends in M02

| Backend | Platform | State |
| --- | --- | --- |
| Null | all | Implemented. One silent device that accepts every valid request exactly. Used by tests and headless runs. |
| ALSA | Linux | Implemented. Enumeration uses `snd_device_name_hint` and probes channels. Opening negotiates format, channels, rate, period and buffer. Built when alsa-lib headers are found (`AV_ENABLE_ALSA`). Tested with ALSA's built-in `null` PCM. |
| WASAPI | Windows | **Planned.** Not implemented. It needs a Windows host to build and test. |
| PipeWire, JACK | Linux | **Planned.** Reached through the ALSA compatibility devices for now. |

## Threading and real-time rules

- `enumerate()` and `open()` are control-thread operations. They may block and allocate.
- The audio callback is not part of M02. It arrives in M03 with a separate interface.
- Device close is idempotent.

## Not yet covered

- Device hot-plug notifications (planned with the engine, M03).
- Latency reporting and device-lost recovery (M03 and M16).

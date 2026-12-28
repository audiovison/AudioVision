# Real-time audio rules

These rules apply to every code path that runs on the audio callback thread (from M03 onward).

1. No heap allocation (`new`, `malloc`, container growth, `std::function` construction).
2. No blocking mutexes or other blocking primitives. Use lock-free queues or atomics.
3. No file I/O, logging to sinks, or console output.
4. No GUI or UI-thread operations.
5. Use preallocated buffers sized during setup, never during processing.
6. Keep DSP processing deterministic for identical input and state.
7. Device failure must be handled without crashing the application.

The audio callback must never depend on the speed of the user interface.

`av::core::Logger` is **not** real-time safe. It takes a mutex and may write to stderr.
It must not be called from audio-thread code.

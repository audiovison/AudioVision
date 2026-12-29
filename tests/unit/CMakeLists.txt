add_executable(av_unit_tests
    main.cpp
    audio/AlsaBackendTests.cpp
    audio/AudioEngineTests.cpp
    audio/AudioTypesTests.cpp
    audio/DeviceManagerTests.cpp
    audio/NullBackendTests.cpp
    audio/ProcessorTests.cpp
    arrange/ArrangementTests.cpp
    arrange/PlayerTests.cpp
    arrange/TimelineTests.cpp
    arrange/WavTests.cpp
    audio/RealtimeTests.cpp
    midi/MidiFileTests.cpp
    mixer/MixerTests.cpp
    mixer/MixerViewTests.cpp
    midi/MidiIntegrationTests.cpp
    midi/MidiMessageTests.cpp
    midi/MidiSchedulerTests.cpp
    ui/FontTests.cpp
    ui/UiTests.cpp
    core/ConfigTests.cpp
    core/EventsTests.cpp
    core/LogTests.cpp
    core/MemoryTests.cpp
    core/ResultTests.cpp
    core/SpscQueueTests.cpp
    core/ThreadingTests.cpp
    core/VersionTests.cpp
    dsp/DspTests.cpp
    fx/FxTests.cpp
)

target_include_directories(av_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../support)

target_link_libraries(av_unit_tests
    PRIVATE AudioVision::Core AudioVision::Audio AudioVision::Arrange AudioVision::Mixer AudioVision::Fx AudioVision::Dsp AudioVision::Midi AudioVision::Ui av_warnings
)

add_test(NAME av_unit_tests COMMAND av_unit_tests)

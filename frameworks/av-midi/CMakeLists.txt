# MIDI framework: messages, byte parser, timed scheduling, MIDI clock and Standard MIDI Files.
# No device I/O here; device backends are a later addition. Depends only on av-core.

add_library(av_midi
    src/MidiClock.cpp
    src/MidiFile.cpp
    src/MidiMessage.cpp
    src/MidiParser.cpp
    src/MidiScheduler.cpp
)

add_library(AudioVision::Midi ALIAS av_midi)

target_include_directories(av_midi
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_midi
    PUBLIC  AudioVision::Core
    PRIVATE av_warnings
)

target_compile_features(av_midi PUBLIC cxx_std_20)

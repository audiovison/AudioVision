# Mixer framework: channel strips, groups, aux buses, master, inserts and meters, plus a
# MixerView built from av-ui widgets. Depends on av-core, av-audio, av-dsp and av-ui.
# No device or threading code (parameters are atomics; the audio thread drives process()).

add_library(av_mixer
    src/Mixer.cpp
    src/MixerView.cpp
)

add_library(AudioVision::Mixer ALIAS av_mixer)

target_include_directories(av_mixer
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_mixer
    PUBLIC  AudioVision::Core AudioVision::Audio AudioVision::Dsp AudioVision::Ui
    PRIVATE av_warnings
)

target_compile_features(av_mixer PUBLIC cxx_std_20)

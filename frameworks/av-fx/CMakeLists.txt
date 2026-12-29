# Built-in effects: gain, parametric EQ, lowpass/highpass filter and delay. Each effect is an
# av::mixer::Insert. Depends on av-core, av-audio, av-dsp and av-mixer.

add_library(av_fx
    src/Effects.cpp
)

add_library(AudioVision::Fx ALIAS av_fx)

target_include_directories(av_fx
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_fx
    PUBLIC  AudioVision::Core AudioVision::Audio AudioVision::Dsp AudioVision::Mixer
    PRIVATE av_warnings
)

target_compile_features(av_fx PUBLIC cxx_std_20)

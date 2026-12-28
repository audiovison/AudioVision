# DSP framework: pure signal processing. No device, window or threading dependencies.

add_library(av_dsp
    src/Biquad.cpp
    src/DelayLine.cpp
    src/Meter.cpp
    src/SmoothedValue.cpp
)

add_library(AudioVision::Dsp ALIAS av_dsp)

target_include_directories(av_dsp
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_dsp
    PUBLIC  AudioVision::Core
    PRIVATE av_warnings
)

target_compile_features(av_dsp PUBLIC cxx_std_20)

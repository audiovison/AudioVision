# ALSA backend (Linux). Enabled when alsa-lib development headers and library are found.
option(AV_ENABLE_ALSA "Build the ALSA audio backend when alsa-lib is available" ON)

set(AV_AUDIO_HAS_ALSA OFF)
if(AV_ENABLE_ALSA AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_path(AV_ALSA_INCLUDE_DIR NAMES alsa/asoundlib.h)
    find_library(AV_ALSA_LIBRARY NAMES asound)
    if(AV_ALSA_INCLUDE_DIR AND AV_ALSA_LIBRARY)
        set(AV_AUDIO_HAS_ALSA ON)
    endif()
endif()
message(STATUS "AudioVision audio: ALSA backend ${AV_AUDIO_HAS_ALSA}")

add_library(av_audio
    src/AudioEngine.cpp
    src/AudioTypes.cpp
    src/DeviceManager.cpp
    src/NullBackend.cpp
    src/Processors.cpp
)

add_library(AudioVision::Audio ALIAS av_audio)

target_include_directories(av_audio
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_audio
    PUBLIC  AudioVision::Core
    PRIVATE av_warnings
)

target_compile_features(av_audio PUBLIC cxx_std_20)

if(AV_AUDIO_HAS_ALSA)
    target_sources(av_audio PRIVATE src/AlsaBackend.cpp)
    # alsa-lib is C code; its headers are SYSTEM includes so our strict warnings do not apply to them.
    target_include_directories(av_audio SYSTEM PRIVATE ${AV_ALSA_INCLUDE_DIR})
    target_link_libraries(av_audio PRIVATE ${AV_ALSA_LIBRARY})
    target_compile_definitions(av_audio PUBLIC AV_AUDIO_HAS_ALSA=1)
endif()

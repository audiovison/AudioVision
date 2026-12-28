# Arrangement framework: tracks, clips, audio assets, tempo helpers, an AudioProcessor that plays
# an arrangement, and WAV read/write. Depends on av-core and av-audio. No device or window code.

add_library(av_arrange
    src/Arrangement.cpp
    src/ArrangementPlayer.cpp
    src/Timeline.cpp
    src/Wav.cpp
)

add_library(AudioVision::Arrange ALIAS av_arrange)

target_include_directories(av_arrange
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_arrange
    PUBLIC  AudioVision::Core AudioVision::Audio
    PRIVATE av_warnings
)

target_compile_features(av_arrange PUBLIC cxx_std_20)

add_executable(audiovision
    src/main.cpp
)

target_link_libraries(audiovision
    PRIVATE AudioVision::Core AudioVision::Audio AudioVision::Ui AudioVision::Mixer av_warnings
)

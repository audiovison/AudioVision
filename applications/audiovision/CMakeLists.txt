add_executable(audiovision
    src/main.cpp
)

target_link_libraries(audiovision
    PRIVATE AudioVision::Core av_warnings
)

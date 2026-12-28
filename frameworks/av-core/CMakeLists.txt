find_package(Threads REQUIRED)

add_library(av_core
    src/Config.cpp
    src/Log.cpp
    src/Memory.cpp
    src/Result.cpp
    src/Threading.cpp
)

add_library(AudioVision::Core ALIAS av_core)

target_include_directories(av_core
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# Version macros come from the top-level project() so that every consumer
# (application, tests, future frameworks) sees the same version.
target_compile_definitions(av_core PUBLIC
    AV_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    AV_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    AV_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

target_link_libraries(av_core
    PUBLIC  Threads::Threads
    PRIVATE av_warnings
)

target_compile_features(av_core PUBLIC cxx_std_20)

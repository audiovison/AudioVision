cmake_minimum_required(VERSION 3.21)

project(AudioVision
    VERSION 0.0.1
    DESCRIPTION "AudioVision - Professional Digital Audio Workstation"
    LANGUAGES CXX)

# ---- Global language and build policy --------------------------------------
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

option(AV_BUILD_TESTS "Build the AudioVision test suite" ON)
option(AV_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# ---- Compiler warnings ------------------------------------------------------
add_library(av_warnings INTERFACE)
if(MSVC)
    target_compile_options(av_warnings INTERFACE /W4 /permissive- /utf-8)
    if(AV_WARNINGS_AS_ERRORS)
        target_compile_options(av_warnings INTERFACE /WX)
    endif()
else()
    target_compile_options(av_warnings INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(AV_WARNINGS_AS_ERRORS)
        target_compile_options(av_warnings INTERFACE -Werror)
    endif()
endif()

# ---- Frameworks and applications -------------------------------------------
add_subdirectory(frameworks/av-core)
add_subdirectory(frameworks/av-audio)
add_subdirectory(frameworks/av-dsp)
add_subdirectory(frameworks/av-midi)
add_subdirectory(frameworks/av-ui)
add_subdirectory(frameworks/av-arrange)
add_subdirectory(frameworks/av-mixer)
add_subdirectory(frameworks/av-fx)
add_subdirectory(applications/audiovision)

if(AV_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests/unit)
endif()

# UI framework: software widget toolkit. Layout, input routing and rendering into a canvas.
# No window, GPU or font dependencies yet. Depends only on av-core.

add_library(av_ui
    src/Canvas.cpp
    src/Font.cpp
    src/Layout.cpp
    src/Png.cpp
    src/Ui.cpp
    src/Widget.cpp
    src/Widgets.cpp
)

add_library(AudioVision::Ui ALIAS av_ui)

target_include_directories(av_ui
    PUBLIC  ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_link_libraries(av_ui
    PUBLIC  AudioVision::Core
    PRIVATE av_warnings
)

target_compile_features(av_ui PUBLIC cxx_std_20)

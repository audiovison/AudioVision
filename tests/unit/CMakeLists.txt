add_executable(av_unit_tests
    main.cpp
    core/LogTests.cpp
    core/VersionTests.cpp
)

target_include_directories(av_unit_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/../support)

target_link_libraries(av_unit_tests
    PRIVATE AudioVision::Core av_warnings
)

add_test(NAME av_unit_tests COMMAND av_unit_tests)

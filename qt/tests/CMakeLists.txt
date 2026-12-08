find_package(Qt6 REQUIRED COMPONENTS Test)

set(BUGSHOT_TEST_SOURCES test_bugshot.cpp test_mcp_stdio.cpp)
if(WIN32)
    list(APPEND BUGSHOT_TEST_SOURCES test_window_capture.cpp)
    list(APPEND BUGSHOT_TEST_SOURCES test_capture_resources.cpp)
endif()

add_executable(bugshot_tests ${BUGSHOT_TEST_SOURCES})
target_link_libraries(bugshot_tests PRIVATE bugshot_ui Qt6::Test)
add_dependencies(bugshot_tests bugshot_mcp)
if(MSVC)
    target_compile_options(bugshot_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(bugshot_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()
bugshot_moc_sources(bugshot_tests
    test_bugshot.cpp
    test_mcp_stdio.cpp
)
if(WIN32)
    bugshot_moc_sources(bugshot_tests
        test_window_capture.cpp
        test_capture_resources.cpp
    )
endif()

add_test(NAME bugshot_tests COMMAND bugshot_tests -platform offscreen)
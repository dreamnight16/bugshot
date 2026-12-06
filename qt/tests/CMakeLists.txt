find_package(Qt6 REQUIRED COMPONENTS Test)

add_executable(bugshot_tests test_bugshot.cpp ../src/ui/capture_overlay.cpp)
target_link_libraries(bugshot_tests PRIVATE bugshot_core Qt6::Test)
if(MSVC)
    target_compile_options(bugshot_tests PRIVATE /W4 /permissive-)
else()
    target_compile_options(bugshot_tests PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_test(NAME bugshot_tests COMMAND bugshot_tests -platform offscreen)

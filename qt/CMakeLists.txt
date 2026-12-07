cmake_minimum_required(VERSION 3.24)
project(BugshotQt VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets)
qt_standard_project_setup()
set(CMAKE_AUTOUIC OFF)

set(BUGSHOT_CORE_SOURCES
    src/core/annotation.cpp
    src/core/annotation_renderer.cpp
    src/core/commands.cpp
    src/core/document.cpp
    src/core/geometry.cpp
    src/infra/session_store.cpp
)
if(WIN32)
    list(APPEND BUGSHOT_CORE_SOURCES
        src/platform/win/screen_capture.cpp
        src/platform/win/window_capture.cpp
        src/platform/win/uia_probe.cpp
    )
endif()

add_library(bugshot_core STATIC ${BUGSHOT_CORE_SOURCES})
target_include_directories(bugshot_core PUBLIC src)
target_link_libraries(bugshot_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)
if(WIN32)
    target_link_libraries(bugshot_core PRIVATE ole32 oleaut32 uuid user32 gdi32 dwmapi)
endif()
target_compile_definitions(bugshot_core PUBLIC BUGSHOT_VERSION="${PROJECT_VERSION}")
if(MSVC)
    target_compile_options(bugshot_core PRIVATE /W4 /permissive-)
else()
    target_compile_options(bugshot_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_library(bugshot_ui STATIC
    src/ui/main_window.cpp
    src/ui/canvas_widget.cpp
    src/ui/capture_overlay.cpp
    src/ui/icons.cpp
    src/ui/uia_probe_runner.cpp
    src/ui/window_capture_runner.cpp
)
target_link_libraries(bugshot_ui PUBLIC bugshot_core)

qt_add_executable(bugshot_qt WIN32
    src/main.cpp
    resources/resources.qrc
)
target_link_libraries(bugshot_qt PRIVATE bugshot_ui)
if(WIN32)
    target_link_libraries(bugshot_qt PRIVATE user32 gdi32 shell32)
endif()

qt_add_executable(bugshot_mcp
    src/mcp/main.cpp
    src/mcp/mcp_server.cpp
    src/mcp/session_reader.cpp
)
target_link_libraries(bugshot_mcp PRIVATE bugshot_core)
set_target_properties(bugshot_mcp PROPERTIES WIN32_EXECUTABLE FALSE)

install(TARGETS bugshot_qt bugshot_mcp RUNTIME DESTINATION .)

enable_testing()
add_subdirectory(tests)
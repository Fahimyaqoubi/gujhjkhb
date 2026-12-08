
cmake_minimum_required(VERSION 3.21)

project(gujhjkhb
    VERSION 1.0.0
    DESCRIPTION "NOVEXA - Android Emulator Manager"
    LANGUAGES CXX
)

# C++ configuration
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Qt automatic tools
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

# Find Qt
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Concurrent
)

find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS
    Core
    Gui
    Widgets
    Concurrent
)

# Collect project sources
file(GLOB_RECURSE PROJECT_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cc"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cxx"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.h"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.hpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.ui"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/*.qrc"
)

# Explicitly include main.cpp
list(APPEND PROJECT_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
)

list(REMOVE_DUPLICATES PROJECT_SOURCES)

# Verify entry point file
if(NOT EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")
    message(FATAL_ERROR "src/main.cpp was not found")
endif()

# Create executable
add_executable(gujhjkhb
    ${PROJECT_SOURCES}
)

# Include directories
target_include_directories(gujhjkhb PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/core"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/ui"
)

# Application version
target_compile_definitions(gujhjkhb PRIVATE
    NOVEXA_VERSION="${PROJECT_VERSION}"
    NOMINMAX
    WIN32_LEAN_AND_MEAN
)

# Qt libraries
target_link_libraries(gujhjkhb PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Concurrent
)

# Windows configuration
if(WIN32)
    target_link_libraries(gujhjkhb PRIVATE
        dwmapi
    )

    # Keep the standard main() entry point
    set_target_properties(gujhjkhb PROPERTIES
        WIN32_EXECUTABLE FALSE
    )
endif()

# Compiler warnings
if(MSVC)
    target_compile_options(gujhjkhb PRIVATE /W4)
else()
    target_compile_options(gujhjkhb PRIVATE -Wall -Wextra)
endif()

message(STATUS "NOVEXA version: ${PROJECT_VERSION}")
message(STATUS "Qt version: ${QT_VERSION}")
message(STATUS "C++ standard: ${CMAKE_CXX_STANDARD}")

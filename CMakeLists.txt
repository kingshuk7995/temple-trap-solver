cmake_minimum_required(VERSION 3.21)

# ------------------------------------------------------------
# Project setup
# ------------------------------------------------------------
project(temple_trap LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

# Default build type
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING
        "Choose the type of build: Debug, Release, RelWithDebInfo, MinSizeRel" FORCE)
endif()

# ------------------------------------------------------------
# Compiler flags
# ------------------------------------------------------------
if(MSVC)
    message(STATUS "Configuring for MSVC compiler")
    add_compile_definitions(_SILENCE_ALL_CXX17_DEPRECATION_WARNINGS)
    add_compile_options(/W4 /EHsc /arch:AVX2)
else()
    message(STATUS "Configuring for GCC/Clang")
    add_compile_options(-Wall -Wextra -Wpedantic)
    set(CMAKE_CXX_FLAGS_RELEASE "-O3 -march=native -DNDEBUG")
endif()

message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")

# ------------------------------------------------------------
# Dependencies (unordered-dense via vcpkg, prebuilt Qt6 via FetchQt)
# ------------------------------------------------------------
find_package(unordered_dense CONFIG REQUIRED)
include(${CMAKE_SOURCE_DIR}/cmake/FetchQt.cmake)

# ------------------------------------------------------------
# Executable target
# ------------------------------------------------------------
set(SOURCES
    src/main.cpp
    src/game_model.hpp
)

add_executable(temple_trap ${SOURCES})

target_include_directories(temple_trap PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_compile_definitions(temple_trap PRIVATE
    TEMPLE_TRAP_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
)

target_link_libraries(temple_trap PRIVATE
    unordered_dense::unordered_dense
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
)

# Set RPATH on Linux/macOS so the binary finds the fetched Qt6 libs automatically
if(DEFINED TEMPLE_TRAP_QT_PREFIX AND NOT WIN32)
    set_target_properties(temple_trap PROPERTIES
        BUILD_RPATH "${TEMPLE_TRAP_QT_PREFIX}/lib"
        INSTALL_RPATH "${TEMPLE_TRAP_QT_PREFIX}/lib"
    )
endif()

# Copy QML files and levels.json next to the built executable
add_custom_command(TARGET temple_trap POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/qml $<TARGET_FILE_DIR:temple_trap>/qml
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/levels.json $<TARGET_FILE_DIR:temple_trap>/levels.json
)

# Copy compile_commands.json to source directory for clangd / IDE tooling
if(CMAKE_EXPORT_COMPILE_COMMANDS)
    add_custom_command(TARGET temple_trap POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/compile_commands.json
    )
endif()

# Enable LTO/IPO for Release builds when supported
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
if(ipo_supported AND CMAKE_BUILD_TYPE STREQUAL "Release")
    set_property(TARGET temple_trap PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()

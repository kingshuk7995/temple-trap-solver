cmake_minimum_required(VERSION 3.15)

# ------------------------------------------------------------
# Project setup
# ------------------------------------------------------------
project(temple_trap LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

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
# Fetch nanobind & ankerl/unordered_dense
# ------------------------------------------------------------
find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)

include(FetchContent)
FetchContent_Declare(
  nanobind
  GIT_REPOSITORY https://github.com/wjakob/nanobind.git
  GIT_TAG v2.0.0
)
FetchContent_Declare(
  unordered_dense
  GIT_REPOSITORY https://github.com/martinus/unordered_dense.git
  GIT_TAG v4.5.0
)
FetchContent_MakeAvailable(nanobind unordered_dense)

# ------------------------------------------------------------
# Source files
# ------------------------------------------------------------
set(SOURCES
    src/bindings.cpp
)

nanobind_add_module(temple_trap_core ${SOURCES})
target_include_directories(temple_trap_core PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(temple_trap_core PRIVATE unordered_dense::unordered_dense)

# Enable LTO/IPO for Release builds when supported
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
if(ipo_supported AND CMAKE_BUILD_TYPE STREQUAL "Release")
    set_property(TARGET temple_trap_core PROPERTY INTERPROCEDURAL_OPTIMIZATION TRUE)
endif()


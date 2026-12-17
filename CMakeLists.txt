cmake_minimum_required(VERSION 3.21)

# ------------------------------------------------------------
# Project setup (C++23 Emscripten WebAssembly Solver)
# ------------------------------------------------------------
project(temple_trap LANGUAGES CXX)

if(NOT EMSCRIPTEN)
    message(FATAL_ERROR
        "Temple Trap targets WebAssembly via Emscripten.\n"
        "Use: source $EMSDK/emsdk_env.sh && cmake --workflow --preset wasm-release")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING
        "Choose the type of build: Debug, Release, RelWithDebInfo, MinSizeRel" FORCE)
endif()

add_compile_options(-Wall -Wextra -Wpedantic)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -DNDEBUG")

message(STATUS "Configuring Temple Trap WASM (${CMAKE_BUILD_TYPE})")

# ------------------------------------------------------------
# Dependencies (ankerl/unordered_dense)
# ------------------------------------------------------------
find_package(unordered_dense CONFIG QUIET)
if(NOT unordered_dense_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        unordered_dense
        GIT_REPOSITORY https://github.com/martinus/unordered_dense.git
        GIT_TAG v4.5.0
    )
    FetchContent_MakeAvailable(unordered_dense)
endif()

# ------------------------------------------------------------
# WebAssembly target (outputs into build/ and syncs to web/public/)
# ------------------------------------------------------------
add_executable(temple_trap_wasm src/wasm_bindings.cpp)
set_target_properties(temple_trap_wasm PROPERTIES
    OUTPUT_NAME "temple_trap"
    SUFFIX ".js"
)
target_include_directories(temple_trap_wasm PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(temple_trap_wasm PRIVATE unordered_dense::unordered_dense)
target_link_options(temple_trap_wasm PRIVATE
    -lembind
    -sMODULARIZE=1
    -sEXPORT_NAME=createTempleTrapModule
    -sALLOW_MEMORY_GROWTH=1
    -sENVIRONMENT=web
)

# Sync compiled WASM module and levels.json into Vite's web/public/
add_custom_target(temple_trap_web_sync ALL
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_SOURCE_DIR}/web/public
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE_DIR:temple_trap_wasm>/temple_trap.js
        ${CMAKE_SOURCE_DIR}/web/public/temple_trap.js
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        $<TARGET_FILE_DIR:temple_trap_wasm>/temple_trap.wasm
        ${CMAKE_SOURCE_DIR}/web/public/temple_trap.wasm
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${CMAKE_SOURCE_DIR}/levels.json
        ${CMAKE_SOURCE_DIR}/web/public/levels.json
    COMMENT "Syncing temple_trap WASM module and levels.json into web/public/"
)
add_dependencies(temple_trap_web_sync temple_trap_wasm)

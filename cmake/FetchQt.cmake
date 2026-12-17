# Automatically fetches official prebuilt Qt6 binaries via aqtinstall if Qt6
# is not already installed on the system or cached in ${CMAKE_SOURCE_DIR}/qt.

set(TEMPLE_TRAP_QT_VERSION "6.8.3" CACHE STRING "Qt6 version to auto-fetch via aqtinstall")
set(TEMPLE_TRAP_QT_DIR "${CMAKE_SOURCE_DIR}/qt" CACHE PATH "Directory for cached prebuilt Qt6 SDK")

# Determine host/arch/subdir for aqtinstall
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(_qt_host "linux")
    set(_qt_arch "linux_gcc_64")
    set(_qt_subdir "gcc_64")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    set(_qt_host "windows")
    set(_qt_arch "win64_msvc2022_64")
    set(_qt_subdir "msvc2022_64")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(_qt_host "mac")
    set(_qt_arch "clang_64")
    set(_qt_subdir "macos")
else()
    message(FATAL_ERROR "Unsupported host OS for automatic Qt6 fetch: ${CMAKE_SYSTEM_NAME}")
endif()

set(_qt_cached_prefix "${TEMPLE_TRAP_QT_DIR}/${TEMPLE_TRAP_QT_VERSION}/${_qt_subdir}")

# 1. Check cached SDK first
if(EXISTS "${_qt_cached_prefix}/lib/cmake/Qt6/Qt6Config.cmake")
    list(PREPEND CMAKE_PREFIX_PATH "${_qt_cached_prefix}")
endif()

# 2. Try finding Qt6 (either cached or system-installed)
find_package(Qt6 QUIET COMPONENTS Core Gui Qml Quick QuickControls2)

# 3. If not found, download official prebuilt Qt6 binaries via aqtinstall
if(NOT Qt6_FOUND)
    message(STATUS "Qt6 not found; fetching prebuilt Qt ${TEMPLE_TRAP_QT_VERSION} (${_qt_arch}) into ${TEMPLE_TRAP_QT_DIR}...")

    find_program(_aqt_exe NAMES aqt)
    find_program(_uvx_exe NAMES uvx)

    if(_aqt_exe)
        set(_aqt_cmd "${_aqt_exe}")
    elseif(_uvx_exe)
        set(_aqt_cmd "${_uvx_exe}" "--from" "aqtinstall" "aqt")
    else()
        message(FATAL_ERROR
            "Qt6 was not found and neither 'aqt' nor 'uvx' is available to auto-fetch it.\n"
            "Install uv (https://docs.astral.sh/uv/) or aqtinstall, or pass -DCMAKE_PREFIX_PATH=/path/to/Qt6.")
    endif()

    execute_process(
        COMMAND ${_aqt_cmd} install-qt ${_qt_host} desktop ${TEMPLE_TRAP_QT_VERSION} ${_qt_arch}
                -O "${TEMPLE_TRAP_QT_DIR}"
        RESULT_VARIABLE _aqt_res
    )
    if(NOT _aqt_res EQUAL 0)
        message(FATAL_ERROR "Failed to download Qt ${TEMPLE_TRAP_QT_VERSION} via aqtinstall (exit code ${_aqt_res}).")
    endif()

    list(PREPEND CMAKE_PREFIX_PATH "${_qt_cached_prefix}")
    find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)
endif()

# Export prefix for RPATH / runtime plugin lookup
if(EXISTS "${_qt_cached_prefix}/lib")
    set(TEMPLE_TRAP_QT_PREFIX "${_qt_cached_prefix}")
endif()

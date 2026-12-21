# Dartomat -- top-level build for all parts:
#
#   Dartomat_common/     shared Qt-free code (ring type, line protocol)
#   Dartomat_app/        the scoring app (display; macOS, iOS, Windows, Android, Linux)
#   Dartomat_detection/  camera-based dart detection (Raspberry Pi first)
#
# Pick the parts per machine with the options below, e.g. on the Pi:
#   cmake -S . -B build -DDARTOMAT_BUILD_APP=OFF -DDARTOMAT_BUILD_DETECTION=ON
cmake_minimum_required(VERSION 3.21)

project(Dartomat LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Without optimization the image processing would be several times slower.
get_property(isMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CMAKE_BUILD_TYPE AND NOT isMultiConfig)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

option(DARTOMAT_BUILD_APP "Build the Dartomat app" ON)
option(DARTOMAT_BUILD_DETECTION "Build the dart detection (Raspberry Pi)" OFF)
option(DARTOMAT_BUILD_TESTS "Build the test suites" ON)

if(DARTOMAT_BUILD_TESTS)
    enable_testing()
endif()

add_subdirectory(Dartomat_common)

if(DARTOMAT_BUILD_APP)
    add_subdirectory(Dartomat_app)
endif()

if(DARTOMAT_BUILD_DETECTION)
    add_subdirectory(Dartomat_detection)
endif()

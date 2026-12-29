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

# Visual C++ otherwise reads the sources and stores their text in the
# Windows code page: the heart of Killer ("\u2665") became a "?".
if(MSVC)
    add_compile_options(/utf-8)
endif()

# Without optimization the image processing would be several times slower.
get_property(isMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT CMAKE_BUILD_TYPE AND NOT isMultiConfig)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Debug, Release, RelWithDebInfo or MinSizeRel" FORCE)
endif()

option(DARTOMAT_BUILD_APP "Build the Dartomat app" ON)
option(DARTOMAT_BUILD_DETECTION "Build the dart detection (Raspberry Pi)" OFF)
option(DARTOMAT_BUILD_TESTS "Build the test suites" ON)
# All-in-one mode: the app runs the detection itself with cameras on the same
# computer, switched on in its settings. Part of every desktop app (Mac,
# Windows, Linux) -- not a choice, so there is one variant only (a normal
# variable: it also overrides an OFF left in older build folders' caches).
# Needs OpenCV 4 like the detection.
unset(DARTOMAT_WITH_LOCAL_DETECTION CACHE) # the old option, left in older build folders
if(IOS OR ANDROID)
    set(DARTOMAT_WITH_LOCAL_DETECTION OFF)
else()
    set(DARTOMAT_WITH_LOCAL_DETECTION ON)
    # Where to find OpenCV 4 unless told: the small one of
    # Dartomat_detection/setup/build_opencv.sh(.ps1) if it was built, else
    # Homebrew's opencv@4 (its plain "opencv" is version 5).
    if(NOT OpenCV_DIR)
        if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/build-deps/opencv/lib/cmake/opencv4/OpenCVConfig.cmake")
            set(OpenCV_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build-deps/opencv/lib/cmake/opencv4")
        elseif(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/build-deps/opencv/OpenCVConfig.cmake")
            set(OpenCV_DIR "${CMAKE_CURRENT_SOURCE_DIR}/build-deps/opencv")
        elseif(APPLE AND EXISTS "/opt/homebrew/opt/opencv@4")
            list(APPEND CMAKE_PREFIX_PATH "/opt/homebrew/opt/opencv@4")
        endif()
    endif()
endif()

if(DARTOMAT_BUILD_TESTS)
    enable_testing()
endif()

# Qt once for the whole project, before the subfolders: Qt writes the list of
# commands its deploy scripts may use from the Qt6::Core of the first folder
# that finds it, and a Qt6::Core found later in another folder doesn't add to
# it -- the Windows package then failed with "Unknown CMake command
# qt6_deploy_qml_imports". Found up here, every folder shares one Qt6::Core.
if(DARTOMAT_BUILD_APP)
    find_package(Qt6 REQUIRED COMPONENTS Core Qml)
endif()

add_subdirectory(Dartomat_common)

if(DARTOMAT_BUILD_APP)
    add_subdirectory(Dartomat_app)
endif()

# The app only needs the detection's libraries; DARTOMAT_BUILD_DETECTION adds
# its programs and tests.
if(DARTOMAT_BUILD_DETECTION OR (DARTOMAT_BUILD_APP AND DARTOMAT_WITH_LOCAL_DETECTION))
    add_subdirectory(Dartomat_detection)
endif()

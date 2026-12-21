# Built from the top-level CMakeLists.txt with -DDARTOMAT_BUILD_DETECTION=ON.
project(DartomatDetection VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core)
find_package(Threads REQUIRED)

# The detection itself. Free of Qt, Bluetooth and the app: it emits
# DeviceMessages, and the program using it decides where they go.
add_library(DartomatDetection STATIC
    config/DetectorConfig.cpp
    config/DetectorConfig.h
    logging/Logger.cpp
    logging/Logger.h
    vision/CameraDiscovery.cpp
    vision/CameraDiscovery.h
    vision/DartDetector.cpp
    vision/DartDetector.h
)

target_include_directories(DartomatDetection PUBLIC
    ${PROJECT_SOURCE_DIR}
)

target_link_libraries(DartomatDetection PUBLIC
    DartomatCommon
    Threads::Threads
)

# Reading and writing the configuration as JSON (Qt Core).
add_library(DartomatDetectionConfig STATIC
    config/ConfigFile.cpp
    config/ConfigFile.h
)

target_link_libraries(DartomatDetectionConfig PUBLIC
    DartomatDetection
    Qt6::Core
)

add_subdirectory(detector)
add_subdirectory(tools/ble_check)

if(DARTOMAT_BUILD_TESTS)
    add_subdirectory(tests)
endif()

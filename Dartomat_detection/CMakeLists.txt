# Built from the top-level CMakeLists.txt with -DDARTOMAT_BUILD_DETECTION=ON.
project(DartomatDetection VERSION 0.1.0 LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Core Bluetooth)
find_package(OpenCV 4 REQUIRED COMPONENTS core imgproc imgcodecs videoio calib3d)
find_package(Threads REQUIRED)

# The detection itself. Free of Qt, Bluetooth and the app: it emits
# DeviceMessages, and the program using it decides where they go.
add_library(DartomatDetection STATIC
    calibration/AutoCalibration.cpp
    calibration/AutoCalibration.h
    calibration/BoardCalibrator.cpp
    calibration/BoardCalibrator.h
    calibration/BoardOverlay.cpp
    calibration/BoardOverlay.h
    calibration/CameraModel.cpp
    calibration/CameraModel.h
    calibration/ModelFitter.cpp
    calibration/ModelFitter.h
    calibration/NumberRing.cpp
    calibration/NumberRing.h
    calibration/RoughBoardFinder.cpp
    calibration/RoughBoardFinder.h
    config/DetectorConfig.cpp
    config/DetectorConfig.h
    detection/BoardWatcher.cpp
    detection/BoardWatcher.h
    detection/DartFinder.cpp
    detection/DartFinder.h
    detection/DetectionWorker.cpp
    detection/DetectionWorker.h
    detection/Diagnostics.cpp
    detection/Diagnostics.h
    detection/PictureChange.cpp
    detection/PictureChange.h
    logging/Logger.cpp
    logging/Logger.h
    recording/Recording.cpp
    recording/Recording.h
    recording/RecordingWriter.cpp
    recording/RecordingWriter.h
    vision/CameraDiscovery.cpp
    vision/CameraDiscovery.h
    vision/CameraGroup.cpp
    vision/CameraGroup.h
    vision/CameraSource.h
    vision/DartDetector.cpp
    vision/DartDetector.h
    vision/Frame.cpp
    vision/Frame.h
    vision/LiveCamera.cpp
    vision/LiveCamera.h
)

target_include_directories(DartomatDetection PUBLIC
    ${PROJECT_SOURCE_DIR}
)

target_include_directories(DartomatDetection SYSTEM PUBLIC
    ${OpenCV_INCLUDE_DIRS}
)

target_link_libraries(DartomatDetection PUBLIC
    DartomatCommon
    Threads::Threads
    ${OpenCV_LIBS}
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

# The rest is for the detection as its own program (the Pi). An app built
# with DARTOMAT_WITH_LOCAL_DETECTION only needs the libraries above.
if(NOT DARTOMAT_BUILD_DETECTION)
    return()
endif()

# What the command-line programs share: finding the configuration, console
# input, stopping on Ctrl+C.
add_library(DartomatDetectionHost STATIC
    host/HostSupport.cpp
    host/HostSupport.h
)

target_link_libraries(DartomatDetectionHost PUBLIC
    DartomatDetectionConfig
)

# The link to the app on another device: a Bluetooth LE peripheral.
add_library(DartomatDetectionBluetooth STATIC
    bluetooth/AppLink.cpp
    bluetooth/AppLink.h
    bluetooth/BlePeripheral.cpp
    bluetooth/BlePeripheral.h
    bluetooth/LinePeripheral.h
)

set_target_properties(DartomatDetectionBluetooth PROPERTIES AUTOMOC ON)

target_link_libraries(DartomatDetectionBluetooth PUBLIC
    DartomatDetection
    Qt6::Core
    Qt6::Bluetooth
)

add_subdirectory(detector)
add_subdirectory(tools/benchmark)
add_subdirectory(tools/ble_check)
add_subdirectory(tools/evaluate)
add_subdirectory(tools/record)

if(DARTOMAT_BUILD_TESTS)
    add_subdirectory(tests)
endif()

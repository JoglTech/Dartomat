add_executable(test_logger test_logger.cpp TestSupport.h)
target_link_libraries(test_logger PRIVATE DartomatDetection)
add_test(NAME test_logger COMMAND test_logger)

add_executable(test_detector_config test_detector_config.cpp TestSupport.h)
target_link_libraries(test_detector_config PRIVATE DartomatDetectionConfig)
add_test(NAME test_detector_config COMMAND test_detector_config)

add_executable(test_dart_detector test_dart_detector.cpp TestCameras.h TestSupport.h)
target_link_libraries(test_dart_detector PRIVATE DartomatDetection)
add_test(NAME test_dart_detector COMMAND test_dart_detector)

add_executable(test_app_link test_app_link.cpp TestSupport.h)
set_target_properties(test_app_link PROPERTIES AUTOMOC ON)
target_link_libraries(test_app_link PRIVATE DartomatDetectionBluetooth)
add_test(NAME test_app_link COMMAND test_app_link)

add_executable(test_recording test_recording.cpp TestSupport.h)
target_link_libraries(test_recording PRIVATE DartomatDetection)
add_test(NAME test_recording COMMAND test_recording)

add_executable(test_calibration test_calibration.cpp TestCameras.h TestSupport.h)
target_link_libraries(test_calibration PRIVATE DartomatDetection)
target_compile_definitions(test_calibration PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
add_test(NAME test_calibration COMMAND test_calibration)

add_executable(test_detection test_detection.cpp TestCameras.h TestSupport.h)
target_link_libraries(test_detection PRIVATE DartomatDetection)
target_compile_definitions(test_detection PRIVATE TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")
foreach(part rounds removals light unclear detector dark)
    add_test(NAME test_detection_${part} COMMAND test_detection ${part})
endforeach()

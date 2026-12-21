add_executable(dartomat-detector main.cpp)

target_compile_definitions(dartomat-detector PRIVATE
    DARTOMAT_DETECTION_VERSION="${PROJECT_VERSION}"
)

target_link_libraries(dartomat-detector PRIVATE
    DartomatDetectionBluetooth
    DartomatDetectionHost
)

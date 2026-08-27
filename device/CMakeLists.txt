# DartomatDevice - Device library for hardware communication

add_library(DartomatDevice STATIC
    DeviceManager.cpp
    DeviceManager.hpp
    BluetoothManager.cpp
    BluetoothManager.hpp
)

target_include_directories(DartomatDevice PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(DartomatDevice PUBLIC DartomatCore)

target_compile_features(DartomatDevice PUBLIC cxx_std_20)

add_library(DartomatDevice STATIC
    DeviceManager.cpp
    DeviceManager.h
    BluetoothManager.cpp
    BluetoothManager.h
)

target_include_directories(DartomatDevice PUBLIC
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(DartomatDevice PUBLIC
    DartomatCore
)

find_package(Qt6 REQUIRED COMPONENTS Core Bluetooth)

set(CMAKE_AUTOMOC ON)

add_library(DartomatDevice STATIC
    DeviceManager.cpp
    DeviceManager.h
    BluetoothManager.cpp
    BluetoothManager.h
    DeviceTransport.h
    SimulatedBoard.cpp
    SimulatedBoard.h
)

target_include_directories(DartomatDevice PUBLIC
    ${PROJECT_SOURCE_DIR}
)

target_link_libraries(DartomatDevice PUBLIC
    DartomatCore
    Qt6::Core
    Qt6::Bluetooth
)
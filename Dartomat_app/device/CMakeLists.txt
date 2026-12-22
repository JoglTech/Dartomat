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
# All-in-one mode: the detection as one more transport (top-level option).
if(DARTOMAT_WITH_LOCAL_DETECTION)
    target_sources(DartomatDevice PRIVATE
        LocalDetection.cpp
        LocalDetection.h
    )
    target_link_libraries(DartomatDevice PUBLIC DartomatDetection)
    target_compile_definitions(DartomatDevice PUBLIC DARTOMAT_WITH_LOCAL_DETECTION)
endif()

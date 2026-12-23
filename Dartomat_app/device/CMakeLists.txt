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
# All-in-one mode: the detection as one more transport (desktop only, see the
# top-level CMakeLists.txt). Its own library rather than more sources of
# DartomatDevice: a build folder made before it was switched on then still gets
# its moc code (AUTOMOC of an existing target missed the added header, which
# broke the link with "undefined vtable for LocalDetection").
if(DARTOMAT_WITH_LOCAL_DETECTION)
    add_library(DartomatLocalDetection STATIC
        LocalDetection.cpp
        LocalDetection.h
    )
    target_include_directories(DartomatLocalDetection PUBLIC ${PROJECT_SOURCE_DIR})
    target_link_libraries(DartomatLocalDetection PUBLIC
        DartomatCommon
        DartomatDetection
        Qt6::Core
        Qt6::Bluetooth
    )
    target_link_libraries(DartomatDevice PUBLIC DartomatLocalDetection)
    target_compile_definitions(DartomatDevice PUBLIC DARTOMAT_WITH_LOCAL_DETECTION)
endif()

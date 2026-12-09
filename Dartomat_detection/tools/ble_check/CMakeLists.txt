# Phase 0 check: advertises the Nordic UART Service like a Dartomat board
# and sends protocol lines typed on the console. Proves the Pi's BLE
# peripheral role works with the real app before any image processing.
find_package(Qt6 REQUIRED COMPONENTS Core Bluetooth)

add_executable(dartomat-ble-check
    main.cpp
    BlePeripheral.cpp
    BlePeripheral.h
)

set_target_properties(dartomat-ble-check PROPERTIES AUTOMOC ON)

target_include_directories(dartomat-ble-check PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_link_libraries(dartomat-ble-check PRIVATE
    DartomatCommon
    Qt6::Core
    Qt6::Bluetooth
)

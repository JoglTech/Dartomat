# Advertises like a Dartomat board and sends protocol lines typed on the
# console: checks the Bluetooth link without cameras.
add_executable(dartomat-ble-check main.cpp)

target_link_libraries(dartomat-ble-check PRIVATE
    DartomatDetectionBluetooth
)

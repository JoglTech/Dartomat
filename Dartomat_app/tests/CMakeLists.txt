find_package(Qt6 REQUIRED COMPONENTS Core)

add_executable(test_game test_game.cpp)
target_link_libraries(test_game PRIVATE DartomatCore)
add_test(NAME test_game COMMAND test_game)

add_executable(test_protocol test_protocol.cpp)
target_link_libraries(test_protocol PRIVATE DartomatCore)
add_test(NAME test_protocol COMMAND test_protocol)

add_executable(test_scoring test_scoring.cpp)
target_link_libraries(test_scoring PRIVATE DartomatCore)
add_test(NAME test_scoring COMMAND test_scoring)

add_executable(test_storage test_storage.cpp)
target_link_libraries(test_storage PRIVATE DartomatStorage Qt6::Core)
add_test(NAME test_storage COMMAND test_storage)

# GameController is compiled straight into this test (the app itself is an
# executable, not a library). Qml is needed for QJSEngine/QQmlEngine used
# by its QML singleton factory, not for running any QML.
find_package(Qt6 REQUIRED COMPONENTS Qml)
add_executable(test_game_controller
    test_game_controller.cpp
    ${CMAKE_SOURCE_DIR}/app/controllers/GameController.cpp
    ${CMAKE_SOURCE_DIR}/app/controllers/GameController.h
)
set_target_properties(test_game_controller PROPERTIES AUTOMOC ON)
target_link_libraries(test_game_controller PRIVATE DartomatStorage Qt6::Core Qt6::Qml)
add_test(NAME test_game_controller COMMAND test_game_controller)

# DeviceManager with the simulated board only -- no Bluetooth hardware or
# OS permissions involved.
add_executable(test_device_manager test_device_manager.cpp TestWait.h)
target_link_libraries(test_device_manager PRIVATE DartomatDevice Qt6::Core)
add_test(NAME test_device_manager COMMAND test_device_manager)

# Board -> device -> game -> storage, wired like app/main.cpp.
add_executable(test_end_to_end
    test_end_to_end.cpp
    TestWait.h
    ${CMAKE_SOURCE_DIR}/app/controllers/GameController.cpp
    ${CMAKE_SOURCE_DIR}/app/controllers/GameController.h
)
set_target_properties(test_end_to_end PROPERTIES AUTOMOC ON)
target_link_libraries(test_end_to_end PRIVATE DartomatDevice DartomatStorage Qt6::Core Qt6::Qml)
add_test(NAME test_end_to_end COMMAND test_end_to_end)

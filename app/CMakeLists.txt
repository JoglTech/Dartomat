# Dartomat App - Main application target

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

add_executable(Dartomat
    main.cpp
    controllers/GameController.cpp
    controllers/GameController.hpp
    controllers/DeviceController.cpp
    controllers/DeviceController.hpp
    controllers/StatisticsController.cpp
    controllers/StatisticsController.hpp
    controllers/SettingsController.cpp
    controllers/SettingsController.hpp
    qml.qrc
)

set_target_properties(Dartomat PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_link_libraries(Dartomat PRIVATE
    Qt6::Core
    Qt6::Gui
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Bluetooth
    DartomatCore
    DartomatDevice
    DartomatStorage
)

target_include_directories(Dartomat PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
    ${CMAKE_CURRENT_SOURCE_DIR}/../device
    ${CMAKE_CURRENT_SOURCE_DIR}/../storage
)

target_compile_features(Dartomat PUBLIC cxx_std_20)

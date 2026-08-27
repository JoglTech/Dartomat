# Dartomat App - Main application target

set(QML_FILES
    qml/Main.qml
    qml/App.qml
    qml/pages/HomePage.qml
    qml/pages/GamePage.qml
    qml/pages/PlayersPage.qml
    qml/pages/StatisticsPage.qml
    qml/pages/SettingsPage.qml
    qml/components/Dartboard.qml
    qml/components/ScoreDisplay.qml
    qml/components/PlayerCard.qml
    qml/components/ConnectionIndicator.qml
    qml/theme/Colors.qml
    qml/theme/Fonts.qml
    qml/theme/Theme.qml
)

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
    ${QML_FILES}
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

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

target_include_directories(Dartomat PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/../core
    ${CMAKE_CURRENT_SOURCE_DIR}/../device
    ${CMAKE_CURRENT_SOURCE_DIR}/../storage
)

target_compile_features(Dartomat PUBLIC cxx_std_20)

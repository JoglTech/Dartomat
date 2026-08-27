find_package(Qt6 REQUIRED COMPONENTS Core Quick QuickControls2)

qt_standard_project_setup(REQUIRES 6.5)

qt_policy(SET QTP0004 NEW)

qt_add_executable(Dartomat
    main.cpp
    controllers/GameController.cpp
    controllers/GameController.h
    controllers/DeviceController.cpp
    controllers/DeviceController.h
    controllers/StatisticsController.cpp
    controllers/StatisticsController.h
    controllers/SettingsController.cpp
    controllers/SettingsController.h
)

set_target_properties(Dartomat PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
)

target_include_directories(Dartomat PRIVATE
    ${CMAKE_SOURCE_DIR}
)

target_link_libraries(Dartomat PRIVATE
    Qt6::Quick
    Qt6::QuickControls2
    DartomatCore
    DartomatDevice
    DartomatStorage
)

# pragma Singleton in these files marks them as singletons for the QML
# engine; this source property is what makes qt_add_qml_module register
# them as singletons in the module's qmldir. Must be set before the
# qt_add_qml_module() call below, which reads it while processing QML_FILES.
set_source_files_properties(
    qml/theme/Colors.qml
    qml/theme/Fonts.qml
    qml/theme/Theme.qml
    PROPERTIES QT_QML_SINGLETON_TYPE TRUE
)

qt_add_qml_module(Dartomat
    URI Dartomat
    VERSION 1.0
    QML_FILES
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

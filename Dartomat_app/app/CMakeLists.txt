find_package(Qt6 REQUIRED COMPONENTS Core Quick QuickControls2 Bluetooth Sql)

qt_standard_project_setup(REQUIRES 6.5)

qt_policy(SET QTP0004 NEW)

# macOS app icon: copied into the bundle's Resources folder.
set(DARTOMAT_ICNS ${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/dartomat.icns)
set_source_files_properties(${DARTOMAT_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)

qt_add_executable(Dartomat
    main.cpp
    ${DARTOMAT_ICNS}
    controllers/GameController.cpp
    controllers/GameController.h
    controllers/DeviceController.cpp
    controllers/DeviceController.h
    controllers/StatisticsController.cpp
    controllers/StatisticsController.h
    controllers/SettingsController.cpp
    controllers/SettingsController.h
    controllers/PlayerController.cpp
    controllers/PlayerController.h
)

# Used by app/Info.plist.in (CMake substitutes these as ${VAR} when
# processing MACOSX_BUNDLE_INFO_PLIST below). NSBluetoothAlwaysUsageDescription
# in that file is required for BluetoothManager to work on macOS/iOS at all --
# see the comment there.
set(MACOSX_BUNDLE_BUNDLE_NAME "Dartomat")
set(MACOSX_BUNDLE_GUI_IDENTIFIER "org.dartomat.app")
set(MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}")
set(MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
set(MACOSX_BUNDLE_ICON_FILE "dartomat.icns")
set(MACOSX_BUNDLE_COPYRIGHT "© 2026 Jakob Hinterleitner")

set_target_properties(Dartomat PROPERTIES
    WIN32_EXECUTABLE TRUE
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
)

# The version shown in the app (Settings) and reported to the OS comes from
# project(VERSION) in Dartomat_app/CMakeLists.txt -- the single place to
# bump it.
target_compile_definitions(Dartomat PRIVATE DARTOMAT_VERSION="${PROJECT_VERSION}")

# Window/taskbar icon for Windows and Linux (macOS uses the .icns above).
qt_add_resources(Dartomat "app_icons"
    PREFIX "/icons"
    BASE resources/icons
    FILES resources/icons/dartomat-256.png
)

target_include_directories(Dartomat PRIVATE
    ${PROJECT_SOURCE_DIR}
    # The generated QML type registration code includes QML_ELEMENT
    # headers by bare file name (<GameController.h>), so their directory
    # must be on the include path too.
    ${CMAKE_CURRENT_SOURCE_DIR}/controllers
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
        qml/components/Keypad.qml
        qml/components/AppButton.qml
        qml/components/PageHeader.qml
        qml/components/SectionCard.qml
        qml/components/MatchConfigEditor.qml
        qml/components/AppSwitch.qml
        qml/components/BoardProblemBanner.qml
        qml/theme/Colors.qml
        qml/theme/Fonts.qml
        qml/theme/Theme.qml
)

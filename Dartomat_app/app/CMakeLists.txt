find_package(Qt6 REQUIRED COMPONENTS Core Quick QuickControls2 Bluetooth Sql)

qt_standard_project_setup(REQUIRES 6.5)

qt_policy(SET QTP0004 NEW)

# App icon. macOS: the .icns, copied into the bundle's Resources folder.
# iOS: an asset catalog that Xcode compiles. Windows: a resource file that
# also carries the version details. Android: see android/res below.
# Linux: installed next to the desktop entry (Packaging.cmake).
if(IOS)
    set(DARTOMAT_APP_ICON ${CMAKE_CURRENT_SOURCE_DIR}/ios/Assets.xcassets)
elseif(APPLE)
    set(DARTOMAT_APP_ICON ${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/dartomat.icns)
    set_source_files_properties(${DARTOMAT_APP_ICON} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
elseif(WIN32)
    set(DARTOMAT_ICO ${CMAKE_CURRENT_SOURCE_DIR}/resources/icons/dartomat.ico)
    set(MACOSX_BUNDLE_COPYRIGHT "© 2026 Jakob Hinterleitner")
    set(DARTOMAT_APP_ICON ${CMAKE_CURRENT_BINARY_DIR}/dartomat.rc)
    configure_file(windows/dartomat.rc.in ${DARTOMAT_APP_ICON} @ONLY)
endif()

qt_add_executable(Dartomat
    main.cpp
    ${DARTOMAT_APP_ICON}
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
    controllers/TournamentController.cpp
    controllers/TournamentController.h
    controllers/SoundController.cpp
    controllers/SoundController.h
    controllers/DiagnosticsController.cpp
    controllers/DiagnosticsController.h
)

# Used by app/Info.plist.in and app/ios/Info.plist.in (CMake substitutes these as ${VAR} when
# processing MACOSX_BUNDLE_INFO_PLIST below). NSBluetoothAlwaysUsageDescription
# in those files is required for BluetoothManager to work on macOS/iOS at
# all -- see the comment there.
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

if(IOS)
    # Sign with your Apple developer team to run on a device (the simulator
    # needs none): -DDARTOMAT_IOS_TEAM=<team id>, shown in Xcode under
    # Settings > Accounts or in the Apple developer account.
    set(DARTOMAT_IOS_TEAM "" CACHE STRING "Apple developer team id for signing the iOS app")
    set_target_properties(Dartomat PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist.in
        XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${MACOSX_BUNDLE_GUI_IDENTIFIER}
        # 1 = iPhone, 2 = iPad
        XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2"
        XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME AppIcon
    )
    if(DARTOMAT_IOS_TEAM)
        set_target_properties(Dartomat PROPERTIES
            XCODE_ATTRIBUTE_DEVELOPMENT_TEAM ${DARTOMAT_IOS_TEAM}
            XCODE_ATTRIBUTE_CODE_SIGN_STYLE Automatic
        )
    endif()
endif()

if(ANDROID)
    # Must grow with every release: 1.2.3 -> 10203.
    math(EXPR DARTOMAT_VERSION_CODE
        "${PROJECT_VERSION_MAJOR} * 10000 + ${PROJECT_VERSION_MINOR} * 100 + ${PROJECT_VERSION_PATCH}")
    # android/ holds the launcher icon (an adaptive icon: board in front of
    # the tile colour); Qt's manifest template does the rest. The Bluetooth
    # permissions come from the Qt Bluetooth module.
    set_target_properties(Dartomat PROPERTIES
        QT_ANDROID_PACKAGE_SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/android
        QT_ANDROID_PACKAGE_NAME ${MACOSX_BUNDLE_GUI_IDENTIFIER}
        QT_ANDROID_APP_NAME "Dartomat"
        QT_ANDROID_APP_ICON "@mipmap/ic_launcher"
        QT_ANDROID_VERSION_NAME ${PROJECT_VERSION}
        QT_ANDROID_VERSION_CODE ${DARTOMAT_VERSION_CODE}
    )
endif()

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

# Sound effects (Qt Multimedia) and the caller (Qt TextToSpeech). Optional:
# without them the app is built silent (SoundController).
# Both use Qt's private parts, so they must be exactly the Qt version of
# the rest: a half-updated Qt (seen with Homebrew: qtbase 6.12.1 next to
# qtspeech 6.11.1) would make the app crash on start. Then it's built
# silent too.
find_package(Qt6 QUIET OPTIONAL_COMPONENTS Multimedia TextToSpeech)
if(TARGET Qt6::Multimedia AND Qt6Multimedia_VERSION VERSION_EQUAL Qt6Core_VERSION)
    target_link_libraries(Dartomat PRIVATE Qt6::Multimedia)
    target_compile_definitions(Dartomat PRIVATE DARTOMAT_HAS_SOUND_EFFECTS)
elseif(TARGET Qt6::Multimedia)
    message(WARNING "Qt Multimedia ${Qt6Multimedia_VERSION} doesn't match Qt ${Qt6Core_VERSION}: "
                    "the app is built without sound effects")
else()
    message(STATUS "Qt Multimedia not found: the app is built without sound effects")
endif()
if(TARGET Qt6::TextToSpeech AND Qt6TextToSpeech_VERSION VERSION_EQUAL Qt6Core_VERSION)
    target_link_libraries(Dartomat PRIVATE Qt6::TextToSpeech)
    target_compile_definitions(Dartomat PRIVATE DARTOMAT_HAS_SPEECH)
elseif(TARGET Qt6::TextToSpeech)
    message(WARNING "Qt TextToSpeech ${Qt6TextToSpeech_VERSION} doesn't match Qt ${Qt6Core_VERSION}: "
                    "the app is built without the caller")
else()
    message(STATUS "Qt TextToSpeech not found: the app is built without the caller")
endif()
qt_add_resources(Dartomat "app_sounds"
    PREFIX "/sounds"
    BASE resources/sounds
    FILES
        resources/sounds/hit.wav
        resources/sounds/miss.wav
        resources/sounds/bust.wav
        resources/sounds/checkout.wav
        resources/sounds/maximum.wav
        resources/sounds/win.wav
        resources/sounds/takeout.wav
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
        qml/pages/TournamentsPage.qml
        qml/pages/TournamentSetupPage.qml
        qml/pages/TournamentPage.qml
        qml/components/Dartboard.qml
        qml/components/ScoreDisplay.qml
        qml/components/TurnDarts.qml
        qml/components/GlowFrame.qml
        qml/components/PlayerCard.qml
        qml/components/ConnectionIndicator.qml
        qml/components/Keypad.qml
        qml/components/AppButton.qml
        qml/components/PageHeader.qml
        qml/components/SectionCard.qml
        qml/components/GameOptionsEditor.qml
        qml/components/BullOffPanel.qml
        qml/components/CricketBoard.qml
        qml/components/AppSwitch.qml
        qml/components/BoardProblemBanner.qml
        qml/components/TrendChart.qml
        qml/components/HitsChart.qml
        qml/theme/Colors.qml
        qml/theme/Fonts.qml
        qml/theme/Theme.qml
)

# Installing and packaging for Windows and Linux (macOS, iOS and Android
# have their own scripts in tools/).
include(Packaging.cmake)

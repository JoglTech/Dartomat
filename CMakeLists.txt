cmake_minimum_required(VERSION 3.16)

project(Dartomat VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Qt-Komponenten suchen (wir brauchen Core, Gui, Qml, Quick und QuickControls2)
find_package(Qt6 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2)

# Qt 6.5+ verwendet standardmäßig den QML-Resource-Prefix :/qt/qml/
qt_policy(SET QTP0001 NEW)

# Automatische Qt-Tools aktivieren (wichtig für C++)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Ausführbare Datei definieren
qt_add_executable(Dartomat
    main.cpp
)

set_target_properties(Dartomat PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

qt_add_qml_module(Dartomat
    URI Dartomat
    VERSION 1.0
    QML_FILES
        main.qml
)

# Qt-Bibliotheken zum Projekt linken
target_link_libraries(Dartomat PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::QuickControls2)
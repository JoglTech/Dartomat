# Dartomat App — Architecture & Implementation Specification

## 1. Purpose

Dartomat is a cross-platform application for a smart automatic dart scoring system.

## 2. Project Structure

```
Dartomat/
├── CMakeLists.txt
├── app/
│   ├── CMakeLists.txt
│   ├── main.cpp
│   ├── controllers/
│   │   ├── GameController.cpp/.hpp
│   │   ├── DeviceController.cpp/.hpp
│   │   ├── StatisticsController.cpp/.hpp
│   │   └── SettingsController.cpp/.hpp
│   └── qml/
│       ├── Main.qml
│       ├── App.qml
│       ├── pages/
│       │   ├── HomePage.qml
│       │   ├── GamePage.qml
│       │   ├── PlayersPage.qml
│       │   ├── StatisticsPage.qml
│       │   └── SettingsPage.qml
│       ├── components/
│       │   ├── Dartboard.qml
│       │   ├── ScoreDisplay.qml
│       │   ├── PlayerCard.qml
│       │   └── ConnectionIndicator.qml
│       └── theme/
│           ├── Colors.qml
│           ├── Fonts.qml
│           └── Theme.qml
├── core/
│   ├── CMakeLists.txt
│   ├── game/
│   │   ├── Dart.cpp/.hpp
│   │   ├── Player.cpp/.hpp
│   │   ├── GameEngine.cpp/.hpp
│   │   └── GameState.hpp
│   ├── scoring/
│   │   ├── ScoringEngine.cpp/.hpp
│   │   └── Score.hpp
│   └── protocol/
│       ├── DartomatProtocol.cpp/.hpp
│       ├── DeviceMessage.hpp
│       └── DeviceCapabilities.hpp
├── device/
│   ├── CMakeLists.txt
│   ├── DeviceManager.cpp/.hpp
│   └── BluetoothManager.cpp/.hpp
├── storage/
│   ├── CMakeLists.txt
│   └── Database.cpp/.hpp
├── tests/
│   ├── CMakeLists.txt
│   ├── test_game.cpp
│   └── test_protocol.cpp
└── third_party/
```

## 3. CMake Targets

- DartomatCore (STATIC, no Qt)
- DartomatDevice (STATIC, depends on Core)
- DartomatStorage (STATIC, depends on Core)
- Dartomat (executable, depends on Core/Device/Storage)
- test_game (test executable)
- test_protocol (test executable)

## 4. Core Principles

- Core has NO Qt dependencies
- Dependencies: App → Core, Device → Core, Storage → Core
- No circular dependencies
- Controllers bridge Qt/QML with Core/Device/Storage
- QML handles UI only, C++ handles business logic

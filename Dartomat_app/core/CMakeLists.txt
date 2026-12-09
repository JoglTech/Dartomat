add_library(DartomatCore STATIC
    game/Dart.cpp
    game/Dart.h
    game/Player.cpp
    game/Player.h
    game/GameEngine.cpp
    game/GameEngine.h
    game/GameState.h
    scoring/ScoringEngine.cpp
    scoring/ScoringEngine.h
    scoring/Score.cpp
    scoring/Score.h
    protocol/DartomatProtocol.cpp
    protocol/DartomatProtocol.h
    protocol/DeviceMessage.cpp
    protocol/DeviceMessage.h
    protocol/DeviceCapabilities.h
)

target_include_directories(DartomatCore PUBLIC
    ${CMAKE_SOURCE_DIR}
)

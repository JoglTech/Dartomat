# DartomatCore - Core library with game logic, scoring, and protocol definitions
# This library has NO Qt dependencies

add_library(DartomatCore STATIC
    game/Dart.cpp
    game/Dart.hpp
    game/GameEngine.cpp
    game/GameEngine.hpp
    game/GameState.hpp
    game/Player.cpp
    game/Player.hpp
    scoring/ScoringEngine.cpp
    scoring/ScoringEngine.hpp
    scoring/Score.hpp
    protocol/DartomatProtocol.cpp
    protocol/DartomatProtocol.hpp
    protocol/DeviceCapabilities.hpp
    protocol/DeviceMessage.hpp
)

target_include_directories(DartomatCore PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(DartomatCore PUBLIC cxx_std_20)

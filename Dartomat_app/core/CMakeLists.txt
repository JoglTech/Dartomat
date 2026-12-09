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
)

target_include_directories(DartomatCore PUBLIC
    ${PROJECT_SOURCE_DIR}
)

target_link_libraries(DartomatCore PUBLIC
    DartomatCommon
)

add_library(DartomatCore STATIC
    game/Dart.cpp
    game/Dart.h
    game/Player.cpp
    game/Player.h
    game/Game.cpp
    game/Game.h
    game/GameEngine.h
    game/Games.h
    game/GameFactory.cpp
    game/X01Game.cpp
    game/CricketGame.cpp
    game/AroundTheClockGame.cpp
    game/BullOff.cpp
    game/BullOff.h
    game/ShanghaiGame.cpp
    game/EliminationGame.cpp
    game/HighscoreGame.cpp
    game/KillerGame.cpp
    game/SplitscoreGame.cpp
    game/Bobs27Game.cpp
    game/Checkout121Game.cpp
    caller/Caller.cpp
    caller/Caller.h
    util/ZipWriter.cpp
    util/ZipWriter.h
    game/GameState.h
    scoring/ScoringEngine.cpp
    scoring/ScoringEngine.h
    scoring/Score.cpp
    scoring/Score.h
    tournament/Tournament.cpp
    tournament/Tournament.h
)

target_include_directories(DartomatCore PUBLIC
    ${PROJECT_SOURCE_DIR}
)

target_link_libraries(DartomatCore PUBLIC
    DartomatCommon
)

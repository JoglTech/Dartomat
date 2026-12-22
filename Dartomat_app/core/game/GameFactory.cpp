#include "core/game/Games.h"

namespace dartomat::core {

std::unique_ptr<Game> createGame(GameType type)
{
    switch (type) {
    case GameType::X01:
        return std::make_unique<X01Game>();
    case GameType::Cricket:
        return std::make_unique<CricketGame>();
    case GameType::AroundTheClock:
        return std::make_unique<AroundTheClockGame>();
    case GameType::Shanghai:
        return std::make_unique<ShanghaiGame>();
    case GameType::Elimination:
        return std::make_unique<EliminationGame>();
    case GameType::Highscore:
        return std::make_unique<HighscoreGame>();
    case GameType::Killer:
        return std::make_unique<KillerGame>();
    case GameType::Splitscore:
        return std::make_unique<SplitscoreGame>();
    }
    return std::make_unique<X01Game>();
}

std::string gameName(GameType type)
{
    switch (type) {
    case GameType::X01:
        return "X01";
    case GameType::Cricket:
        return "Cricket";
    case GameType::AroundTheClock:
        return "Around the Clock";
    case GameType::Shanghai:
        return "Shanghai";
    case GameType::Elimination:
        return "Elimination";
    case GameType::Highscore:
        return "Highscore";
    case GameType::Killer:
        return "Killer";
    case GameType::Splitscore:
        return "Splitscore";
    }
    return {};
}

bool isValidGameType(int value)
{
    return value >= static_cast<int>(GameType::X01) && value <= static_cast<int>(GameType::Splitscore);
}

int segmentMultiplier(const Dart &dart)
{
    switch (dart.getRing()) {
    case Ring::Single:
        return 1;
    case Ring::Double:
        return 2;
    case Ring::Treble:
        return 3;
    default:
        return 0;
    }
}

} // namespace dartomat::core

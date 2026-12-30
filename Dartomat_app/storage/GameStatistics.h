#ifndef DARTOMAT_STORAGE_GAMESTATISTICS_H
#define DARTOMAT_STORAGE_GAMESTATISTICS_H

#include <string>
#include <vector>

#include "core/game/GameState.h"
#include "storage/Database.h"

namespace dartomat::storage {

// One figure of a game type's statistics, e.g. "MPR 2.41".
struct StatValue
{
    enum class Format
    {
        Count,   // whole number
        Decimal, // one decimal place
        Percent, // one decimal place and "%"
        Double   // a double by its number: "D16", 25 "Bull"
    };

    std::string label;
    double value = 0.0;
    Format format = Format::Count;
    bool available = false; // false: nothing to show yet ("–")
};

// A player's statistics for one game type.
struct GameTypeStatistics
{
    core::GameType type = core::GameType::X01;
    int gamesPlayed = 0;
    int gamesWon = 0;
    int dartsThrown = 0;
    std::vector<StatValue> values; // game-specific figures, in display order
};

// Computes playerId's statistics over games (all of the given type) by
// replaying each game's throws through the game rules, so turns, busts,
// rounds and leg ends come out exactly as they were played. Games whose
// replay doesn't match the stored throws (e.g. Killer, whose numbers are
// random) only contribute what can be read from the darts alone.
GameTypeStatistics computeGameTypeStatistics(core::GameType type, int playerId, const std::vector<GameResult> &games);

// The game type's first figure (e.g. the 3-dart average) game by game, in
// the order of games, for a chart; games where it isn't available are left
// out.
struct TrendPoint
{
    int gameId = 0;
    std::string playedAt;
    double value = 0.0;
};
struct Trend
{
    std::string label; // of the figure
    StatValue::Format format = StatValue::Format::Decimal;
    std::vector<TrendPoint> points;
};
Trend computeTrend(core::GameType type, int playerId, const std::vector<GameResult> &games);

// How often the player hit each number in games of this type: index 0-19
// the numbers 1-20 (any ring), 20 the bull (outer and inner), 21 misses.
std::vector<int> countHitsByNumber(core::GameType type, int playerId, const std::vector<GameResult> &games);

} // namespace dartomat::storage

#endif // DARTOMAT_STORAGE_GAMESTATISTICS_H

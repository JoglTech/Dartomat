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
        Percent  // one decimal place and "%"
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

} // namespace dartomat::storage

#endif // DARTOMAT_STORAGE_GAMESTATISTICS_H

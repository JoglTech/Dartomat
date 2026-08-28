#ifndef DARTOMAT_CORE_GAME_PLAYER_H
#define DARTOMAT_CORE_GAME_PLAYER_H

#include <string>
#include <vector>

#include "core/game/Dart.h"

namespace dartomat::core {

// A game participant: identity plus the running score and throw history
// for the leg currently in progress.
class Player
{
public:
    Player(int id, std::string name);

    int getId() const;
    const std::string &getName() const;

    int getScore() const;
    void setScore(int score);

    const std::vector<Dart> &getCurrentLegThrows() const;

    // Appends a throw to the current leg's history. Does not itself apply
    // the throw to the score -- GameEngine owns scoring/bust rules.
    void recordThrow(const Dart &dart);

    // Removes the most recently recorded throw, if any.
    void undoLastThrow();

    // Clears the throw history for a new leg. Score is reset separately
    // via setScore(), since the starting score is a per-game parameter.
    void resetForNewLeg();

private:
    int mId;
    std::string mName;
    int mScore;
    std::vector<Dart> mCurrentLegThrows;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_PLAYER_H
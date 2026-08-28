#ifndef DARTOMAT_CORE_GAME_GAMEENGINE_H
#define DARTOMAT_CORE_GAME_GAMEENGINE_H

#include <string>
#include <vector>

#include "core/game/Dart.h"
#include "core/game/GameState.h"
#include "core/game/Player.h"

namespace dartomat::core {

// Configuration for a match: starting score and checkout rule are
// per-game parameters (configurable X01), as are how many legs win a set
// and how many sets win the match.
struct GameConfig
{
    int startingScore = 501;
    CheckoutRule checkoutRule = CheckoutRule::DoubleOut;
    int legsToWinSet = 3;
    int setsToWinMatch = 1;
};

// Drives a full match for 1-N players: turn order, scoring/bust rules,
// checkout detection, and leg/set/match progression.
class GameEngine
{
public:
    GameEngine();

    // Starts a new match with the given player names (in throwing order)
    // and configuration. No-op if playerNames is empty.
    void startGame(const std::vector<std::string> &playerNames, const GameConfig &config);

    // Records one dart throw for the current player and advances turn and
    // (on checkout) leg/set/match state. No-op unless the match is
    // currently in progress.
    void recordThrow(const Dart &dart);

    // Reverts the most recently recorded throw and everything it caused
    // (turn advance, bust, checkout, leg/set/match win). Repeatable.
    // No-op if there is nothing left to undo.
    void undoLastThrow();

    // Starts the next leg (and next set, if the current set was just
    // won). Only valid while getState() is LegFinished or SetFinished.
    void startNextLeg();

    GameState getState() const;
    const GameConfig &getConfig() const;
    const std::vector<Player> &getPlayers() const;

    int getCurrentPlayerIndex() const;
    int getDartsThrownInCurrentTurn() const;

    int getCurrentSetNumber() const;
    int getCurrentLegNumberInSet() const;

    int getLegsWon(int playerIndex) const;
    int getSetsWon(int playerIndex) const;

private:
    struct Snapshot
    {
        int playerIndex = 0;
        int playerScoreBefore = 0;
        int currentPlayerIndexBefore = 0;
        int dartsInCurrentTurnBefore = 0;
        GameState stateBefore = GameState::NotStarted;
        int currentSetNumberBefore = 0;
        int currentLegNumberInSetBefore = 0;
        std::vector<int> legsWonInSetBefore;
        std::vector<int> setsWonBefore;
        int legStarterIndexBefore = 0;
    };

    bool isCheckoutValid(const Dart &finishingDart) const;
    void advanceTurn();

    GameConfig mConfig;
    std::vector<Player> mPlayers;
    GameState mState;

    int mCurrentPlayerIndex;
    int mDartsInCurrentTurn;

    int mCurrentSetNumber;
    int mCurrentLegNumberInSet;
    int mLegStarterIndex;

    std::vector<int> mLegsWonInSet;
    std::vector<int> mSetsWon;

    std::vector<Snapshot> mUndoStack;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAMEENGINE_H
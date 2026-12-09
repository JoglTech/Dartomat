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

// What a single recordThrow() call did, so callers (GameController) can
// react to a bust or checkout without re-deriving the rules themselves.
enum class ThrowOutcome
{
    Ignored,  // match not in progress -- nothing was recorded
    Scored,   // normal throw, score reduced (the turn may now be complete)
    Bust,     // whole turn's score discarded, turn complete
    Checkout  // leg won (state is now Leg/Set/MatchFinished)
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

    // Records one dart throw for the current player and (on checkout)
    // advances leg/set/match state. No-op (returns Ignored) unless the
    // match is in progress and the current turn isn't complete yet.
    //
    // The turn never passes on its own: after the 3rd dart or a bust the
    // turn is only marked complete (isTurnComplete()), and endTurn() has
    // to be called to move on -- e.g. once the darts were pulled out of
    // the board, so throws detected in between can't count for anyone.
    ThrowOutcome recordThrow(const Dart &dart);

    // Passes the turn to the next player. Allowed before the turn is
    // complete too (the remaining darts are simply not recorded). Returns
    // false if no match is in progress.
    bool endTurn();

    // True once the current player has thrown 3 darts or busted, until
    // endTurn() is called.
    bool isTurnComplete() const;

    // True if the current (complete) turn ended in a bust.
    bool isTurnBust() const;

    // Reverts the most recently recorded throw and everything it caused
    // (turn advance, bust, checkout, leg/set/match win). Repeatable.
    // No-op if there is nothing left to undo.
    void undoLastThrow();

    // Whether undoLastThrow() would currently revert anything. False at
    // the start of every leg, since the undo stack doesn't cross legs.
    bool canUndo() const;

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

    // Whether a remaining score of exactly `score` can be finished with a
    // single dart under `rule` (e.g. 40 -> D20 under double-out, 50 ->
    // inner bull). Used to flag throws as checkout attempts for stats.
    static bool canFinishWithOneDart(int score, CheckoutRule rule);

private:
    struct Snapshot
    {
        int playerIndex = 0;
        int playerScoreBefore = 0;
        int turnStartScoreBefore = 0;
        bool turnCompleteBefore = false;
        bool turnBustBefore = false;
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
    int mTurnStartScore; // current player's score when their turn began (restored on bust)
    bool mTurnComplete;  // 3 darts thrown or bust -- waiting for endTurn()
    bool mTurnBust;

    int mCurrentSetNumber;
    int mCurrentLegNumberInSet;
    int mLegStarterIndex;

    std::vector<int> mLegsWonInSet;
    std::vector<int> mSetsWon;

    std::vector<Snapshot> mUndoStack;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAMEENGINE_H
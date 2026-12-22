#ifndef DARTOMAT_CORE_GAME_GAME_H
#define DARTOMAT_CORE_GAME_GAME_H

#include <any>
#include <string>
#include <vector>

#include "core/game/Dart.h"
#include "core/game/GameState.h"
#include "core/game/Player.h"

namespace dartomat::core {

// Configuration of a match: the game, its options and the match format.
// Each game reads only the fields that apply to it.
struct GameConfig
{
    GameType type = GameType::X01;

    // Match format, the same for every game.
    int legsToWinSet = 3;
    int setsToWinMatch = 1;

    // X01
    int startingScore = 501;
    CheckInRule checkInRule = CheckInRule::StraightIn;
    CheckoutRule checkoutRule = CheckoutRule::DoubleOut; // also Elimination

    // Cricket
    CricketMode cricketMode = CricketMode::Standard;

    // Around the Clock
    AroundTheClockMode aroundTheClockMode = AroundTheClockMode::Any;
    bool aroundTheClockBull = true; // finish on the bull after the 20

    // Shanghai and Highscore: rounds per leg (Shanghai: target 1..rounds).
    // 0 = the game's default (Shanghai 7, Highscore 10).
    int rounds = 0;

    // Elimination: the score to reach exactly.
    int targetScore = 301;

    // Killer
    int lives = 3;
};

// What a single recordThrow() call did, so callers (GameController) can
// react without re-deriving the rules themselves.
enum class ThrowOutcome
{
    Ignored,  // match not in progress or turn complete -- nothing recorded
    Scored,   // the dart was recorded (the turn may now be complete)
    Bust,     // the turn's score was discarded, turn complete
    Checkout  // the leg is over (state is now Leg/Set/MatchFinished); see
              // getLastLegWinnerIndex() for who won it (-1: a draw)
};

// A match of any game for 1-N players: turn order, legs and sets, undo.
// The rules of each game live in a subclass, which only has to say what
// a dart does (applyDart) and what happens at the end of a turn.
//
// The turn never passes on its own: after the 3rd dart (or a bust) the
// turn is only marked complete, and endTurn() moves on -- e.g. once the
// darts were pulled out of the board.
class Game
{
public:
    Game();
    virtual ~Game();

    Game(const Game &) = delete;
    Game &operator=(const Game &) = delete;

    virtual GameType getType() const = 0;

    // The fewest players the game can be played with.
    virtual int getMinPlayers() const;

    // Starts a new match with the given player names (in throwing order).
    // No-op if there are fewer players than getMinPlayers().
    void startGame(const std::vector<std::string> &playerNames, const GameConfig &config);

    // Records one dart for the current player. Ignored unless the match
    // is in progress and the current turn isn't complete yet.
    ThrowOutcome recordThrow(const Dart &dart);

    // Passes the turn to the next player (skipping players who are out).
    // Allowed before the turn is complete too: the darts not thrown are
    // simply not recorded. Returns false if no match is in progress.
    bool endTurn();

    bool isTurnComplete() const;
    // The current (complete) turn ended in a bust.
    bool isTurnBust() const;

    // Reverts the most recently recorded throw and everything it caused.
    // Repeatable within the current leg.
    void undoLastThrow();
    bool canUndo() const;

    // Starts the next leg (and set). Only valid in Leg/SetFinished.
    void startNextLeg();

    GameState getState() const;
    const GameConfig &getConfig() const;
    const std::vector<Player> &getPlayers() const;

    int getCurrentPlayerIndex() const;
    int getDartsThrownInCurrentTurn() const;
    // The darts of the current turn so far.
    const std::vector<Dart> &getCurrentTurnDarts() const;

    int getCurrentSetNumber() const;
    int getCurrentLegNumberInSet() const;
    // Round of the current leg: 1 until every player has thrown once.
    int getRound() const;

    int getLegsWon(int playerIndex) const;
    int getSetsWon(int playerIndex) const;

    // Who won the leg just finished; -1 while a leg runs or for a draw.
    int getLastLegWinnerIndex() const;
    // The leg just finished was a draw (round games with a tied score).
    bool isLastLegDrawn() const;

    // --- Display ---------------------------------------------------------
    // The big text per player: remaining score, points, next target...
    virtual std::string getScoreText(int playerIndex) const;
    // A short note per player ("Not in yet", "Number 17 · Killer"...).
    virtual std::string getPlayerDetail(int playerIndex) const;
    // Out of the leg (Killer: no lives left).
    virtual bool isPlayerOut(int playerIndex) const;
    // What the current player aims at, e.g. "17", "Any double", "D20".
    virtual std::string getTargetText() const;
    // Total number of rounds in a leg (0: no limit).
    virtual int getRoundLimit() const;
    // A remark on the current turn: "BUST", "HALVED", "SHANGHAI!"...
    const std::string &getTurnNote() const;

protected:
    // Sets up the per-leg state (scores etc.) at the start of every leg.
    virtual void onLegStart() = 0;
    // Called whenever a player's turn starts.
    virtual void onTurnStart();
    // Applies a dart of the current player (already counted in the turn).
    // May call bustTurn(), completeTurn() or finishLeg().
    virtual ThrowOutcome applyDart(const Dart &dart) = 0;
    // Called once a turn is complete (3 darts, bust, or ended early),
    // before it passes on. May call finishLeg().
    virtual void onTurnComplete();

    // The game-specific state, saved and restored for undo.
    virtual std::any saveRules() const = 0;
    virtual void restoreRules(const std::any &rules) = 0;

    // --- Helpers for the games ----------------------------------------
    Player &player(int index);
    int playerCount() const;
    int currentPlayer() const;
    // The current player's score when their turn began.
    int getTurnStartScore() const;
    // No player throws after this turn in the current round.
    bool isLastTurnOfRound() const;
    // The current turn was the last one of the leg's final round.
    bool isFinalTurn() const;

    void bustTurn();
    void completeTurn();
    void setTurnNote(const std::string &note);
    // Ends the leg; winnerIndex -1 = a draw (nobody gets the leg).
    void finishLeg(int winnerIndex);
    // The player with the highest (or lowest) score, -1 on a tie.
    int bestScoreIndex(bool highestWins) const;

private:
    struct Common
    {
        std::vector<Player> players;
        GameState state = GameState::NotStarted;
        int currentPlayer = 0;
        std::vector<Dart> turnDarts;
        int turnStartScore = 0;
        bool turnComplete = false;
        bool turnBust = false;
        std::string turnNote;
        int round = 1;
        int setNumber = 0;
        int legNumberInSet = 0;
        int legStarter = 0;
        std::vector<int> legsWonInSet;
        std::vector<int> setsWon;
        int lastLegWinner = -1;
        bool lastLegDrawn = false;
    };

    struct Snapshot
    {
        Common common;
        std::any rules;
    };

    int nextActivePlayer(int from) const;
    void beginTurn(int playerIndex);

    GameConfig mConfig;
    Common mCommon;
    std::vector<Snapshot> mUndoStack;
};

// A game whose rule state is one copyable value: undo saves and restores it
// as a whole.
template <typename Rules>
class GameWithRules : public Game
{
protected:
    std::any saveRules() const override
    {
        return mRules;
    }

    void restoreRules(const std::any &rules) override
    {
        mRules = std::any_cast<const Rules &>(rules);
    }

    Rules mRules {};
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAME_H

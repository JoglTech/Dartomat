#ifndef DARTOMAT_CORE_GAME_GAMESTATE_H
#define DARTOMAT_CORE_GAME_GAMESTATE_H

namespace dartomat::core {

// Overall progress of a match.
enum class GameState
{
    NotStarted,
    InProgress,
    LegFinished,
    SetFinished,
    MatchFinished
};

// The games the app can run. The values are stored in the database: only
// append, never reorder.
enum class GameType
{
    X01,
    Cricket,
    AroundTheClock,
    Shanghai,
    Elimination,
    Highscore,
    Killer,
    Splitscore,
    Bobs27,
    Checkout121
};

// Rule for what a player must finish a leg on (X01, Elimination).
enum class CheckoutRule
{
    StraightOut,
    DoubleOut,
    MasterOut
};

// Rule for what a player must hit before their darts count (X01).
enum class CheckInRule
{
    StraightIn,
    DoubleIn,
    MasterIn
};

enum class CricketMode
{
    Standard, // points for hits on own closed numbers the others haven't closed
    CutThroat, // those points go to the opponents instead; lowest score wins
    NoScore    // no points at all: first to close everything wins
};

enum class AroundTheClockMode
{
    Any,     // single, double or treble of the target: one step
    Fast,    // single 1 step, double 2, treble 3
    Singles, // only the single segments count
    Doubles, // only the doubles (inner bull for the bull)
    Trebles  // only the trebles (inner bull for the bull)
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAMESTATE_H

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

// Rule for what a player must finish a leg on.
enum class CheckoutRule
{
    StraightOut,
    DoubleOut,
    MasterOut
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAMESTATE_H
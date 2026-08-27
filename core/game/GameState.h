#ifndef DARTOMAT_CORE_GAME_GAMESTATE_H
#define DARTOMAT_CORE_GAME_GAMESTATE_H

namespace dartomat::core {

// Placeholder for the overall state of a game. Values will be refined once
// game logic is implemented.
enum class GameState
{
    NotStarted,
    InProgress,
    Finished
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAMESTATE_H

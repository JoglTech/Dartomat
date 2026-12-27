#ifndef DARTOMAT_CORE_GAME_BULLOFF_H
#define DARTOMAT_CORE_GAME_BULLOFF_H

#include <optional>
#include <vector>

#include "core/game/Dart.h"

namespace dartomat::core {

// One dart thrown at the bull to decide who starts.
struct BullOffThrow
{
    Dart dart;
    double distanceMm = -1.0; // from the centre; negative: not known
};

// The bull-off before a match: every player throws one dart at the bull,
// in line-up order; the closest starts. The bullseye beats the outer bull,
// which beats every other field; among those, the distance from the centre
// decides if it is known for both darts. Two darts in the same bull ring,
// or two darts nobody can tell apart (no distance, e.g. entered on the
// keypad), are a tie: the tied players throw again, in reverse order, until
// one is closest. Everybody else plays in the order of how close they came:
// whoever lost a rethrow comes before those who were out earlier.
class BullOff
{
public:
    // Darts closer than this to each other count as equally close.
    static constexpr double kSameDistanceMm = 0.5;

    void start(int playerCount);

    // A player is still to throw.
    bool isRunning() const;
    bool isDecided() const;

    // Whose dart is next (player index), -1 once decided.
    int getThrower() const;
    void record(const Dart &dart, double distanceMm = -1.0);

    // Ends it: player starts (e.g. when the darts can't be told apart).
    void decide(int player);

    bool canUndo() const;
    void undo();

    // 1 for the first round, 2+ for rethrows after a tie.
    int getRound() const;
    // Still competing in the current round.
    bool isCompeting(int player) const;
    // The player's latest dart, if any.
    const std::optional<BullOffThrow> &getThrow(int player) const;

    int getWinner() const; // -1 until decided
    // The order to play in: by how close each came, the winner first. The
    // losers of a rethrow come before those who were out in an earlier
    // round; players that can't be told apart keep their line-up order.
    // Empty until decided.
    std::vector<int> getOrder() const;

    // <0: a is closer to the bull, 0: can't tell them apart, >0: b is.
    static int compare(const BullOffThrow &a, const BullOffThrow &b);

private:
    struct State
    {
        std::vector<int> competitors; // this round, in throwing order
        std::vector<int> placed;      // out in earlier rounds, closest first
        std::size_t next = 0;         // index into competitors
        std::vector<std::optional<BullOffThrow>> throws;
        int round = 1;
        int winner = -1;
    };

    void finishRound();

    State mState;
    std::vector<State> mHistory; // before each change, for undo
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_BULLOFF_H

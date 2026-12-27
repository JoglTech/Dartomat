#include "core/game/BullOff.h"

#include <algorithm>
#include <cmath>

namespace dartomat::core {

namespace {

// Lower is closer: bullseye, outer bull, any other field, a miss.
int ringClass(Ring ring)
{
    switch (ring) {
    case Ring::InnerBull:
        return 0;
    case Ring::OuterBull:
        return 1;
    case Ring::Single:
    case Ring::Double:
    case Ring::Treble:
        return 2;
    case Ring::Miss:
        break;
    }
    return 3;
}

} // namespace

void BullOff::start(int playerCount)
{
    mState = State {};
    for (int i = 0; i < playerCount; ++i) {
        mState.competitors.push_back(i);
    }
    mState.throws.assign(static_cast<std::size_t>(std::max(playerCount, 0)), std::nullopt);
    mHistory.clear();
    if (playerCount == 1) {
        mState.winner = 0;
    }
}

bool BullOff::isRunning() const
{
    return !mState.competitors.empty() && mState.winner < 0;
}

bool BullOff::isDecided() const
{
    return mState.winner >= 0;
}

int BullOff::getThrower() const
{
    return isRunning() ? mState.competitors[mState.next] : -1;
}

void BullOff::record(const Dart &dart, double distanceMm)
{
    if (!isRunning()) {
        return;
    }
    mHistory.push_back(mState);
    mState.throws[static_cast<std::size_t>(getThrower())] = BullOffThrow { dart, distanceMm };
    if (++mState.next == mState.competitors.size()) {
        finishRound();
    }
}

void BullOff::finishRound()
{
    const auto &throws = mState.throws;
    const auto throwOf = [&](int player) { return *throws[static_cast<std::size_t>(player)]; };

    // The closest of this round, and everyone just as close.
    int best = mState.competitors.front();
    for (const int player : mState.competitors) {
        if (compare(throwOf(player), throwOf(best)) < 0) {
            best = player;
        }
    }
    std::vector<int> tied;
    for (const int player : mState.competitors) {
        if (compare(throwOf(player), throwOf(best)) == 0) {
            tied.push_back(player);
        }
    }

    // Those out now rank ahead of those out in earlier rounds.
    std::vector<int> out;
    for (const int player : mState.competitors) {
        if (std::find(tied.begin(), tied.end(), player) == tied.end()) {
            out.push_back(player);
        }
    }
    std::sort(out.begin(), out.end()); // line-up order among equals
    std::stable_sort(out.begin(), out.end(),
                     [&](int a, int b) { return compare(throwOf(a), throwOf(b)) < 0; });
    mState.placed.insert(mState.placed.begin(), out.begin(), out.end());

    if (tied.size() == 1) {
        mState.competitors = tied; // the others are placed now
        mState.winner = best;
        return;
    }
    // Throw again, the other way round.
    std::reverse(tied.begin(), tied.end());
    mState.competitors = tied;
    mState.next = 0;
    ++mState.round;
}

void BullOff::decide(int player)
{
    if (!isRunning() || player < 0 || player >= static_cast<int>(mState.throws.size())) {
        return;
    }
    mHistory.push_back(mState);
    mState.winner = player;
}

bool BullOff::canUndo() const
{
    return !mHistory.empty();
}

void BullOff::undo()
{
    if (mHistory.empty()) {
        return;
    }
    mState = mHistory.back();
    mHistory.pop_back();
}

int BullOff::getRound() const
{
    return mState.round;
}

bool BullOff::isCompeting(int player) const
{
    return isRunning()
        && std::find(mState.competitors.begin(), mState.competitors.end(), player) != mState.competitors.end();
}

const std::optional<BullOffThrow> &BullOff::getThrow(int player) const
{
    static const std::optional<BullOffThrow> kNone;
    if (player < 0 || player >= static_cast<int>(mState.throws.size())) {
        return kNone;
    }
    return mState.throws[static_cast<std::size_t>(player)];
}

int BullOff::getWinner() const
{
    return mState.winner;
}

std::vector<int> BullOff::getOrder() const
{
    std::vector<int> order;
    const int count = static_cast<int>(mState.throws.size());
    if (mState.winner < 0) {
        return order;
    }
    // The winner, those still competing when it was decided (by hand) in
    // line-up order, then everybody out earlier.
    const std::vector<int> competing = [this] {
        std::vector<int> players = mState.competitors;
        std::sort(players.begin(), players.end());
        return players;
    }();
    order.push_back(mState.winner);
    for (const std::vector<int> *group : { &competing, &mState.placed }) {
        for (const int player : *group) {
            if (std::find(order.begin(), order.end(), player) == order.end()) {
                order.push_back(player);
            }
        }
    }
    for (int i = 0; i < count; ++i) { // in case of a player nobody placed
        if (std::find(order.begin(), order.end(), i) == order.end()) {
            order.push_back(i);
        }
    }
    return order;
}

int BullOff::compare(const BullOffThrow &a, const BullOffThrow &b)
{
    const int classA = ringClass(a.dart.getRing());
    const int classB = ringClass(b.dart.getRing());
    if (classA != classB) {
        return classA < classB ? -1 : 1;
    }
    // Both in the same bull ring, both missed, or no way to tell: a tie.
    if (classA != 2 || a.distanceMm < 0.0 || b.distanceMm < 0.0
        || std::abs(a.distanceMm - b.distanceMm) < kSameDistanceMm) {
        return 0;
    }
    return a.distanceMm < b.distanceMm ? -1 : 1;
}

} // namespace dartomat::core

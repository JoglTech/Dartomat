#include "core/tournament/Tournament.h"

#include <algorithm>
#include <tuple>

namespace dartomat::core {

namespace {

int nextPowerOfTwo(int value)
{
    int size = 1;
    while (size < value) {
        size *= 2;
    }
    return size;
}

// Seed numbers (0 = top seed) in bracket order for a bracket of `size`:
// 1 v 8, 4 v 5, 2 v 7, 3 v 6 for 8. Top seeds meet as late as possible, and
// the byes of a short field go to them.
std::vector<int> seedPositions(int size)
{
    std::vector<int> positions{ 0 };
    while (static_cast<int>(positions.size()) < size) {
        const int doubled = static_cast<int>(positions.size()) * 2;
        std::vector<int> next;
        for (const int seed : positions) {
            next.push_back(seed);
            next.push_back(doubled - 1 - seed);
        }
        positions = std::move(next);
    }
    return positions;
}

} // namespace

int Tournament::getMinPlayers(TournamentFormat format)
{
    return format == TournamentFormat::GroupsKnockout ? 6 : 3;
}

Tournament::SetupError Tournament::check(int playerCount, const TournamentSettings &settings)
{
    if (playerCount > kMaxPlayers) {
        return SetupError::TooManyPlayers;
    }
    if (playerCount < getMinPlayers(settings.format)) {
        return SetupError::TooFewPlayers;
    }
    if (settings.format != TournamentFormat::GroupsKnockout) {
        return SetupError::None;
    }
    if (settings.groupCount < 2 || playerCount < 3 * settings.groupCount) {
        return SetupError::BadGroups;
    }
    const int smallestGroup = playerCount / settings.groupCount;
    if (settings.advancePerGroup < 1 || settings.advancePerGroup > smallestGroup - 1) {
        return SetupError::BadAdvance;
    }
    return SetupError::None;
}

bool Tournament::setup(int playerCount, const TournamentSettings &settings)
{
    mSettings = settings;
    mPlayerCount = 0;
    mGroups.clear();
    mMatches.clear();
    mKnockoutRounds = 0;
    mKnockoutSize = 0;

    if (check(playerCount, settings) != SetupError::None) {
        return false;
    }
    mPlayerCount = playerCount;

    switch (settings.format) {
    case TournamentFormat::Knockout: {
        buildKnockout(nextPowerOfTwo(playerCount));
        std::vector<int> seeds(playerCount);
        for (int i = 0; i < playerCount; ++i) {
            seeds[i] = i;
        }
        seedKnockout(seeds);
        break;
    }
    case TournamentFormat::League: {
        std::vector<int> everybody(playerCount);
        for (int i = 0; i < playerCount; ++i) {
            everybody[i] = i;
        }
        mGroups.push_back(everybody);
        buildRoundRobin(0, everybody);
        break;
    }
    case TournamentFormat::GroupsKnockout: {
        // Snake order, so every group gets a fair share of the seeds:
        // A B C C B A A B C ...
        const int groups = settings.groupCount;
        mGroups.assign(groups, {});
        for (int i = 0; i < playerCount; ++i) {
            const int row = i / groups;
            const int column = i % groups;
            mGroups[row % 2 == 0 ? column : groups - 1 - column].push_back(i);
        }
        for (int group = 0; group < groups; ++group) {
            buildRoundRobin(group, mGroups[group]);
        }
        // Matchday 1 of every group first, then matchday 2...
        std::stable_sort(mMatches.begin(), mMatches.end(), [](const TournamentMatch &a, const TournamentMatch &b) {
            return a.round < b.round;
        });
        for (int i = 0; i < static_cast<int>(mMatches.size()); ++i) {
            mMatches[i].number = i;
        }
        buildKnockout(nextPowerOfTwo(groups * settings.advancePerGroup));
        break;
    }
    }
    return true;
}

void Tournament::buildRoundRobin(int group, const std::vector<int> &members)
{
    // Circle method: the first stays, the others rotate one place a round.
    std::vector<int> circle = members;
    if (circle.size() % 2 == 1) {
        circle.push_back(-1); // sits out this round
    }
    const int size = static_cast<int>(circle.size());
    for (int round = 0; round < size - 1; ++round) {
        for (int i = 0; i < size / 2; ++i) {
            int a = circle[i];
            int b = circle[size - 1 - i];
            if (a < 0 || b < 0) {
                continue;
            }
            // Alternates who is named first (and so throws first without
            // a bull-off) for the fixed player.
            if (i == 0 && round % 2 == 1) {
                std::swap(a, b);
            }
            TournamentMatch match;
            match.number = static_cast<int>(mMatches.size());
            match.stage = TournamentStage::Group;
            match.group = group;
            match.round = round + 1;
            match.playerA = a;
            match.playerB = b;
            mMatches.push_back(match);
        }
        std::rotate(circle.begin() + 1, circle.end() - 1, circle.end());
    }
}

void Tournament::buildKnockout(int size)
{
    mKnockoutSize = size;
    mKnockoutRounds = 0;
    for (int matches = size / 2; matches >= 1; matches /= 2) {
        ++mKnockoutRounds;
        for (int slot = 0; slot < matches; ++slot) {
            TournamentMatch match;
            match.number = static_cast<int>(mMatches.size());
            match.stage = TournamentStage::Knockout;
            match.group = -1;
            match.round = mKnockoutRounds;
            match.slot = slot;
            mMatches.push_back(match);
        }
    }
}

TournamentMatch *Tournament::knockoutMatch(int round, int slot)
{
    for (TournamentMatch &match : mMatches) {
        if (match.stage == TournamentStage::Knockout && match.round == round && match.slot == slot) {
            return &match;
        }
    }
    return nullptr;
}

void Tournament::seedKnockout(const std::vector<int> &seeds)
{
    const std::vector<int> positions = seedPositions(mKnockoutSize);
    const int seedCount = static_cast<int>(seeds.size());
    for (int slot = 0; slot < mKnockoutSize / 2; ++slot) {
        TournamentMatch *match = knockoutMatch(1, slot);
        const int seedA = positions[2 * slot];
        const int seedB = positions[2 * slot + 1];
        match->playerA = seedA < seedCount ? seeds[seedA] : -1;
        match->playerB = seedB < seedCount ? seeds[seedB] : -1;
        if (match->playerA < 0 || match->playerB < 0) {
            match->bye = true;
            match->winner = std::max(match->playerA, match->playerB);
            advance(*match);
        }
    }
}

void Tournament::advance(const TournamentMatch &match)
{
    if (match.stage != TournamentStage::Knockout || match.round >= mKnockoutRounds) {
        return;
    }
    TournamentMatch *next = knockoutMatch(match.round + 1, match.slot / 2);
    if (match.slot % 2 == 0) {
        next->playerA = match.winner;
    } else {
        next->playerB = match.winner;
    }
}

bool Tournament::recordResult(int matchNumber, int winner, int scoreA, int scoreB, int gameId)
{
    if (matchNumber < 0 || matchNumber >= static_cast<int>(mMatches.size())) {
        return false;
    }
    TournamentMatch &match = mMatches[matchNumber];
    if (!match.isPlayable() || (winner != match.playerA && winner != match.playerB) || scoreA < 0 || scoreB < 0) {
        return false;
    }
    if ((winner == match.playerA && scoreA <= scoreB) || (winner == match.playerB && scoreB <= scoreA)) {
        return false;
    }

    match.winner = winner;
    match.scoreA = scoreA;
    match.scoreB = scoreB;
    match.gameId = gameId;

    if (match.stage == TournamentStage::Knockout) {
        advance(match);
    } else if (mSettings.format == TournamentFormat::GroupsKnockout && isGroupStageFinished()) {
        fillKnockoutFromGroups();
    }
    return true;
}

void Tournament::fillKnockoutFromGroups()
{
    // Group winners first (in group order), then the runners-up...: with
    // the bracket's seeding a group winner meets another group's runner-up.
    std::vector<int> seeds;
    for (int place = 0; place < mSettings.advancePerGroup; ++place) {
        for (int group = 0; group < getGroupCount(); ++group) {
            seeds.push_back(getStandings(group)[place].player);
        }
    }
    seedKnockout(seeds);
}

const TournamentSettings &Tournament::getSettings() const
{
    return mSettings;
}

int Tournament::getPlayerCount() const
{
    return mPlayerCount;
}

const std::vector<TournamentMatch> &Tournament::getMatches() const
{
    return mMatches;
}

std::vector<int> Tournament::getPlayableMatches() const
{
    std::vector<int> playable;
    for (const TournamentMatch &match : mMatches) {
        if (match.isPlayable()) {
            playable.push_back(match.number);
        }
    }
    return playable;
}

int Tournament::getPlayedCount() const
{
    return static_cast<int>(std::count_if(mMatches.begin(), mMatches.end(), [](const TournamentMatch &match) {
        return match.isDone() && !match.bye;
    }));
}

int Tournament::getTotalMatchCount() const
{
    int total = static_cast<int>(std::count_if(mMatches.begin(), mMatches.end(), [](const TournamentMatch &match) {
        return match.stage == TournamentStage::Group;
    }));
    if (mSettings.format == TournamentFormat::Knockout) {
        total += mPlayerCount - 1;
    } else if (mSettings.format == TournamentFormat::GroupsKnockout) {
        total += getGroupCount() * mSettings.advancePerGroup - 1;
    }
    return total;
}

bool Tournament::isFinished() const
{
    if (mPlayerCount == 0) {
        return false;
    }
    if (mSettings.format == TournamentFormat::League) {
        return std::all_of(mMatches.begin(), mMatches.end(), [](const TournamentMatch &match) {
            return match.isDone();
        });
    }
    return mMatches.back().isDone(); // the final
}

int Tournament::getWinner() const
{
    if (!isFinished()) {
        return -1;
    }
    if (mSettings.format == TournamentFormat::League) {
        return getStandings(0).front().player;
    }
    return mMatches.back().winner;
}

int Tournament::getGroupCount() const
{
    return static_cast<int>(mGroups.size());
}

std::vector<int> Tournament::getGroupMembers(int group) const
{
    if (group < 0 || group >= getGroupCount()) {
        return {};
    }
    return mGroups[group];
}

int Tournament::getAdvancePerGroup() const
{
    return mSettings.format == TournamentFormat::GroupsKnockout ? mSettings.advancePerGroup : 0;
}

int Tournament::getKnockoutRounds() const
{
    return mKnockoutRounds;
}

bool Tournament::isGroupStageFinished() const
{
    return std::all_of(mMatches.begin(), mMatches.end(), [](const TournamentMatch &match) {
        return match.stage != TournamentStage::Group || match.isDone();
    });
}

std::vector<TournamentStanding> Tournament::getStandings(int group) const
{
    std::vector<TournamentStanding> table;
    for (const int player : getGroupMembers(group)) {
        TournamentStanding standing;
        standing.player = player;
        table.push_back(standing);
    }
    auto find = [&table](int player) -> TournamentStanding & {
        return *std::find_if(table.begin(), table.end(), [player](const TournamentStanding &standing) {
            return standing.player == player;
        });
    };
    for (const TournamentMatch &match : mMatches) {
        if (match.stage != TournamentStage::Group || match.group != group || !match.isDone()) {
            continue;
        }
        TournamentStanding &a = find(match.playerA);
        TournamentStanding &b = find(match.playerB);
        ++a.played;
        ++b.played;
        a.legsFor += match.scoreA;
        a.legsAgainst += match.scoreB;
        b.legsFor += match.scoreB;
        b.legsAgainst += match.scoreA;
        TournamentStanding &winner = match.winner == match.playerA ? a : b;
        TournamentStanding &loser = match.winner == match.playerA ? b : a;
        ++winner.won;
        ++loser.lost;
        winner.points += kPointsPerWin;
    }

    auto key = [](const TournamentStanding &standing) {
        return std::make_tuple(-standing.points, -(standing.legsFor - standing.legsAgainst), -standing.legsFor);
    };
    std::sort(table.begin(), table.end(), [&key](const TournamentStanding &a, const TournamentStanding &b) {
        return key(a) != key(b) ? key(a) < key(b) : a.player < b.player;
    });
    // Two level on everything else: their match decides.
    for (std::size_t i = 0; i + 1 < table.size(); ++i) {
        if (key(table[i]) != key(table[i + 1])) {
            continue;
        }
        for (const TournamentMatch &match : mMatches) {
            const bool between = match.stage == TournamentStage::Group && match.group == group && match.isDone()
                && ((match.playerA == table[i].player && match.playerB == table[i + 1].player)
                    || (match.playerB == table[i].player && match.playerA == table[i + 1].player));
            if (between && match.winner == table[i + 1].player) {
                std::swap(table[i], table[i + 1]);
                break;
            }
        }
    }
    return table;
}

} // namespace dartomat::core

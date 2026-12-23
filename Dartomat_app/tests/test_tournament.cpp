// Unit tests for local tournaments (core/tournament/Tournament.h): the
// schedules of every format, byes, advancing, group tables and their
// tie-breaks, and what is refused. Plain executable, registered with CTest.

#include <algorithm>
#include <iostream>
#include <set>
#include <string>
#include <utility>

#include "core/tournament/Tournament.h"

using namespace dartomat::core;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

TournamentSettings settingsFor(TournamentFormat format, int groups = 2, int advance = 2)
{
    TournamentSettings settings;
    settings.format = format;
    settings.groupCount = groups;
    settings.advancePerGroup = advance;
    return settings;
}

// Plays every playable match until the tournament is over; the lower
// participant index (= the better seed) always wins 3-1.
int playOut(Tournament &tournament)
{
    int played = 0;
    for (int guard = 0; guard < 1000 && !tournament.isFinished(); ++guard) {
        const auto playable = tournament.getPlayableMatches();
        if (playable.empty()) {
            break;
        }
        const TournamentMatch match = tournament.getMatches()[playable.front()];
        const bool aWins = match.playerA < match.playerB;
        expect(tournament.recordResult(match.number, aWins ? match.playerA : match.playerB, aWins ? 3 : 1,
                                       aWins ? 1 : 3, 100 + played),
               "a playable match takes its result");
        ++played;
    }
    return played;
}

void testKnockoutOfEight()
{
    Tournament tournament;
    expect(tournament.setup(8, settingsFor(TournamentFormat::Knockout)), "8 players: knockout");
    expect(tournament.getKnockoutRounds() == 3, "8 players: 3 rounds");
    expect(tournament.getMatches().size() == 7, "8 players: 7 matches");
    expect(tournament.getTotalMatchCount() == 7, "8 players: 7 to play");

    // 1 v 8, 4 v 5, 2 v 7, 3 v 6 (seeds counted from 0 here)
    const auto &matches = tournament.getMatches();
    expect(matches[0].playerA == 0 && matches[0].playerB == 7, "slot 0: seed 1 v seed 8");
    expect(matches[1].playerA == 3 && matches[1].playerB == 4, "slot 1: seed 4 v seed 5");
    expect(matches[2].playerA == 1 && matches[2].playerB == 6, "slot 2: seed 2 v seed 7");
    expect(matches[3].playerA == 2 && matches[3].playerB == 5, "slot 3: seed 3 v seed 6");
    expect(tournament.getPlayableMatches().size() == 4, "first round: 4 playable");
    expect(!matches[4].isPlayable(), "semi-final waits");

    expect(tournament.recordResult(0, 7, 1, 3, 1), "the underdog wins");
    expect(tournament.getMatches()[4].playerA == 7, "and goes to the semi-final, top half");
    expect(tournament.recordResult(1, 3, 3, 2, 2), "seed 4 wins");
    expect(tournament.getMatches()[4].playerB == 3, "semi-final complete");
    expect(tournament.getMatches()[4].isPlayable(), "semi-final playable");

    playOut(tournament);
    expect(tournament.isFinished(), "knockout finished");
    expect(tournament.getWinner() == 1, "seed 2 wins the rest");
    expect(tournament.getPlayedCount() == 7, "7 played");
}

void testKnockoutWithByes()
{
    Tournament tournament;
    expect(tournament.setup(5, settingsFor(TournamentFormat::Knockout)), "5 players: knockout");
    expect(tournament.getKnockoutRounds() == 3, "5 players: bracket of 8");
    expect(tournament.getTotalMatchCount() == 4, "5 players: 4 matches to play");

    int byes = 0;
    for (const TournamentMatch &match : tournament.getMatches()) {
        if (match.bye) {
            ++byes;
            expect(match.winner >= 0 && match.winner <= 2, "byes go to the top 3 seeds");
        }
    }
    expect(byes == 3, "3 byes");
    expect(tournament.getPlayableMatches().size() == 2, "seed 4 v seed 5, and seeds 2 v 3 (both had byes)");
    // Seed 1 and seed 4/5 winner meet in a semi-final, seeds 2 and 3 already do.
    expect(tournament.getMatches()[5].isPlayable(), "seeds 2 and 3 can play their semi-final");

    const int played = playOut(tournament);
    expect(played == 4, "4 matches played");
    expect(tournament.getWinner() == 0, "top seed wins");
}

void testLeague()
{
    Tournament tournament;
    expect(tournament.setup(5, settingsFor(TournamentFormat::League)), "5 players: league");
    expect(tournament.getMatches().size() == 10, "5 players: 10 matches");
    expect(tournament.getKnockoutRounds() == 0, "no knockout");

    std::set<std::pair<int, int>> pairs;
    for (const TournamentMatch &match : tournament.getMatches()) {
        expect(match.isPlayable(), "every league match is playable from the start");
        pairs.insert({ std::min(match.playerA, match.playerB), std::max(match.playerA, match.playerB) });
    }
    expect(pairs.size() == 10, "everybody meets everybody once");

    // Nobody plays twice on a matchday.
    for (int round = 1; round <= 5; ++round) {
        std::set<int> seen;
        int count = 0;
        for (const TournamentMatch &match : tournament.getMatches()) {
            if (match.round == round) {
                seen.insert(match.playerA);
                seen.insert(match.playerB);
                count += 2;
            }
        }
        expect(static_cast<int>(seen.size()) == count, "one match per player and matchday");
    }

    playOut(tournament);
    expect(tournament.isFinished(), "league finished");
    const auto table = tournament.getStandings(0);
    expect(table[0].player == 0 && table[0].points == 8 && table[0].won == 4, "seed 1 tops the table");
    expect(table[4].player == 4 && table[4].points == 0, "seed 5 at the bottom");
    expect(table[0].legsFor == 12 && table[0].legsAgainst == 4, "legs counted");
    expect(tournament.getWinner() == 0, "league winner is the top of the table");
}

void testTieBreaks()
{
    // Three players, each wins once: points level.
    Tournament tournament;
    expect(tournament.setup(3, settingsFor(TournamentFormat::League)), "3 players: league");
    for (const TournamentMatch &match : tournament.getMatches()) {
        const int a = match.playerA;
        const int b = match.playerB;
        // 0 beats 1 3-0, 1 beats 2 3-2, 2 beats 0 3-2
        int winner = -1;
        if ((a == 0 && b == 1) || (a == 1 && b == 0)) {
            winner = 0;
        } else if ((a == 1 && b == 2) || (a == 2 && b == 1)) {
            winner = 1;
        } else {
            winner = 2;
        }
        const bool big = winner == 0;
        const int winnerScore = 3;
        const int loserScore = big ? 0 : 2;
        expect(tournament.recordResult(match.number, winner, winner == a ? winnerScore : loserScore,
                                       winner == a ? loserScore : winnerScore, -1),
               "tie-break result");
    }
    const auto table = tournament.getStandings(0);
    // Leg differences: 0: +3-1 = +2, 1: -3+1 = -2, 2: -1+1 = 0
    expect(table[0].player == 0, "best leg difference first");
    expect(table[1].player == 2, "then the next best");
    expect(table[2].player == 1, "worst leg difference last");

    // Two level on everything: their match decides, even against the seed.
    // 0 beats 2 and 3, 1 beats 0 and 3, 2 beats 1, 3 beats 2; all 3-1.
    // 0 and 1: 2 wins, 7:5 legs each.
    Tournament league;
    league.setup(4, settingsFor(TournamentFormat::League));
    const std::set<std::pair<int, int>> wins = { { 0, 2 }, { 0, 3 }, { 1, 0 }, { 1, 3 }, { 2, 1 }, { 3, 2 } };
    for (const TournamentMatch &match : league.getMatches()) {
        const int winner = wins.count({ match.playerA, match.playerB }) ? match.playerA : match.playerB;
        expect(league.recordResult(match.number, winner, winner == match.playerA ? 3 : 1,
                                   winner == match.playerA ? 1 : 3, -1),
               "head-to-head result");
    }
    const auto standings = league.getStandings(0);
    expect(standings[0].points == 4 && standings[1].points == 4, "two level on points");
    expect(standings[0].legsFor == 7 && standings[1].legsFor == 7, "and on legs");
    expect(standings[0].player == 1 && standings[1].player == 0, "1 beat 0, so 1 is first");
}

void testGroupsAndKnockout()
{
    Tournament tournament;
    expect(tournament.setup(8, settingsFor(TournamentFormat::GroupsKnockout, 2, 2)), "8 players in 2 groups");
    expect(tournament.getGroupCount() == 2, "2 groups");
    // Snake: A gets 0, 3, 4, 7; B gets 1, 2, 5, 6
    const auto groupA = tournament.getGroupMembers(0);
    const auto groupB = tournament.getGroupMembers(1);
    expect(groupA == std::vector<int>({ 0, 3, 4, 7 }), "group A seeded in snake order");
    expect(groupB == std::vector<int>({ 1, 2, 5, 6 }), "group B seeded in snake order");
    expect(tournament.getKnockoutRounds() == 2, "4 go through: semi-finals and final");
    expect(tournament.getTotalMatchCount() == 12 + 3, "6 group matches each + 3 knockout");

    // Matchday 1 of both groups comes first.
    expect(tournament.getMatches()[0].round == 1 && tournament.getMatches()[3].round == 1, "matchday 1 first");
    expect(tournament.getMatches()[0].group == 0 && tournament.getMatches()[2].group == 1, "both groups on matchday 1");

    // Play the groups only.
    int guard = 0;
    while (!tournament.isGroupStageFinished() && guard++ < 100) {
        const TournamentMatch match = tournament.getMatches()[tournament.getPlayableMatches().front()];
        expect(match.stage == TournamentStage::Group, "groups are played before the knockout");
        const int winner = std::min(match.playerA, match.playerB);
        tournament.recordResult(match.number, winner, winner == match.playerA ? 3 : 0,
                                winner == match.playerA ? 0 : 3, -1);
    }
    // A: 0 then 3; B: 1 then 2. Semi-finals: A1 v B2, B1 v A2.
    const auto &matches = tournament.getMatches();
    const TournamentMatch &semi1 = matches[12];
    const TournamentMatch &semi2 = matches[13];
    expect(semi1.playerA == 0 && semi1.playerB == 2, "group A winner meets group B runner-up");
    expect(semi2.playerA == 1 && semi2.playerB == 3, "group B winner meets group A runner-up");

    playOut(tournament);
    expect(tournament.isFinished() && tournament.getWinner() == 0, "groups + knockout finished");
}

void testGroupsWithByes()
{
    // 3 groups of 3, 2 each go through = 6 in a bracket of 8.
    Tournament tournament;
    expect(tournament.setup(9, settingsFor(TournamentFormat::GroupsKnockout, 3, 2)), "9 players in 3 groups");
    expect(tournament.getTotalMatchCount() == 9 + 5, "3 per group + 5 knockout");
    const int played = playOut(tournament);
    expect(played == 14, "14 matches played");
    expect(tournament.isFinished(), "finished with byes");
}

void testRefused()
{
    Tournament tournament;
    expect(!tournament.setup(2, settingsFor(TournamentFormat::Knockout)), "knockout needs 3");
    expect(!tournament.setup(2, settingsFor(TournamentFormat::League)), "league needs 3");
    expect(!tournament.setup(5, settingsFor(TournamentFormat::GroupsKnockout, 2, 1)), "groups need 3 each");
    expect(Tournament::check(8, settingsFor(TournamentFormat::GroupsKnockout, 2, 4))
               == Tournament::SetupError::BadAdvance,
           "everybody of a group can't go through");
    expect(Tournament::check(8, settingsFor(TournamentFormat::GroupsKnockout, 1, 1))
               == Tournament::SetupError::BadGroups,
           "one group isn't groups");
    expect(Tournament::check(65, settingsFor(TournamentFormat::Knockout)) == Tournament::SetupError::TooManyPlayers,
           "at most 64");

    expect(tournament.setup(4, settingsFor(TournamentFormat::Knockout)), "4 players");
    const TournamentMatch first = tournament.getMatches()[0];
    expect(first.playerA == 0 && first.playerB == 3, "4 players: 1 v 4");
    expect(!tournament.recordResult(first.number, 1, 3, 0, -1), "the winner must be in the match");
    expect(!tournament.recordResult(first.number, first.playerA, 1, 3, -1), "the winner must have more legs");
    expect(!tournament.recordResult(2, 0, 3, 0, -1), "the final isn't playable yet");
    expect(!tournament.recordResult(99, 0, 3, 0, -1), "no such match");
    expect(tournament.recordResult(first.number, first.playerA, 3, 0, -1), "a proper result");
    expect(!tournament.recordResult(first.number, first.playerA, 3, 0, -1), "not twice");
}

void testReplayGivesSameTournament()
{
    // Stored as count + settings + results: replaying must rebuild it.
    Tournament original;
    original.setup(6, settingsFor(TournamentFormat::GroupsKnockout, 2, 2));
    std::vector<TournamentMatch> recorded;
    int guard = 0;
    while (!original.isFinished() && guard++ < 100) {
        TournamentMatch match = original.getMatches()[original.getPlayableMatches().back()];
        const int winner = std::max(match.playerA, match.playerB);
        match.winner = winner;
        match.scoreA = winner == match.playerA ? 2 : 1;
        match.scoreB = winner == match.playerA ? 1 : 2;
        original.recordResult(match.number, winner, match.scoreA, match.scoreB, -1);
        recorded.push_back(match);
    }
    Tournament replay;
    replay.setup(6, settingsFor(TournamentFormat::GroupsKnockout, 2, 2));
    for (const TournamentMatch &match : recorded) {
        expect(replay.recordResult(match.number, match.winner, match.scoreA, match.scoreB, -1), "replayed result");
    }
    expect(replay.isFinished() && replay.getWinner() == original.getWinner(), "same winner after replay");
}

} // namespace

int main()
{
    testKnockoutOfEight();
    testKnockoutWithByes();
    testLeague();
    testTieBreaks();
    testGroupsAndKnockout();
    testGroupsWithByes();
    testRefused();
    testReplayGivesSameTournament();

    if (gFailures == 0) {
        std::cout << "All tests passed.\n";
        return 0;
    }
    std::cerr << gFailures << " test(s) failed.\n";
    return 1;
}

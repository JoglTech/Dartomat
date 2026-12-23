#ifndef DARTOMAT_CORE_TOURNAMENT_TOURNAMENT_H
#define DARTOMAT_CORE_TOURNAMENT_TOURNAMENT_H

#include <vector>

namespace dartomat::core {

// How a tournament is played.
enum class TournamentFormat
{
    // Single elimination. Byes for the top seeds when the field isn't a
    // power of two.
    Knockout = 0,
    // Everybody plays everybody once; the table decides.
    League = 1,
    // Round-robin groups, the best of each group go on to a knockout.
    GroupsKnockout = 2
};

struct TournamentSettings
{
    TournamentFormat format = TournamentFormat::Knockout;
    // GroupsKnockout only.
    int groupCount = 2;
    int advancePerGroup = 2;
};

enum class TournamentStage
{
    Group = 0, // also every match of a League
    Knockout = 1
};

// One match of the tournament. Players are participant indices: the order
// the participants were seeded in (0 = top seed).
struct TournamentMatch
{
    int number = 0; // index in Tournament::getMatches(), stable
    TournamentStage stage = TournamentStage::Group;
    int group = 0;  // Group stage: the group (League: 0). Knockout: -1.
    int round = 1;  // Group stage: matchday. Knockout: 1 = first round.
    int slot = 0;   // Knockout: position in its round, top to bottom.
    int playerA = -1; // -1: not known yet (knockout) or nobody (bye)
    int playerB = -1;
    bool bye = false; // only one player: they go through without playing
    int winner = -1;
    int scoreA = 0; // legs (or sets) won in the match
    int scoreB = 0;
    int gameId = -1; // the saved game, if played

    bool isDone() const { return winner >= 0; }
    bool isPlayable() const { return !bye && winner < 0 && playerA >= 0 && playerB >= 0; }
};

// A participant's line in a group table.
struct TournamentStanding
{
    int player = -1;
    int played = 0;
    int won = 0;
    int lost = 0;
    int legsFor = 0;
    int legsAgainst = 0;
    int points = 0; // 2 per win
};

// The schedule and results of a local tournament, independent of the games
// played in it: the caller plays each playable match as a normal game and
// reports the result with recordResult(). Knockout matches fill in as the
// rounds before them (or the groups) are decided.
//
// Everything follows from the participant count, the settings and the
// results, so a tournament is stored as just those and rebuilt by replaying
// the results in the order they were recorded.
class Tournament
{
public:
    static constexpr int kMaxPlayers = 64;
    static constexpr int kPointsPerWin = 2;

    // Why setup() refused (None if it didn't).
    enum class SetupError
    {
        None,
        TooFewPlayers,
        TooManyPlayers,
        BadGroups,  // < 2 groups, or a group would have fewer than 3 players
        BadAdvance  // must be 1 .. smallest group - 1, and at least 2 in total
    };

    static SetupError check(int playerCount, const TournamentSettings &settings);
    static int getMinPlayers(TournamentFormat format);

    // Builds the schedule for playerCount participants. False (and empty)
    // if the settings don't fit.
    bool setup(int playerCount, const TournamentSettings &settings);

    const TournamentSettings &getSettings() const;
    int getPlayerCount() const;
    const std::vector<TournamentMatch> &getMatches() const;

    // Records a played match. `winner` must be one of its two players and
    // the scores must agree with it. False if the match isn't playable.
    bool recordResult(int matchNumber, int winner, int scoreA, int scoreB, int gameId);

    // Matches that can be played now, in schedule order.
    std::vector<int> getPlayableMatches() const;
    int getPlayedCount() const;
    // Matches that will be played in all (byes don't count).
    int getTotalMatchCount() const;

    bool isFinished() const;
    int getWinner() const; // -1 until finished

    // Groups (League: one group with everybody).
    int getGroupCount() const;
    std::vector<int> getGroupMembers(int group) const;
    // Ordered: points, leg difference, legs won, head to head, seed.
    std::vector<TournamentStanding> getStandings(int group) const;
    bool isGroupStageFinished() const;
    // How many of each group go through (0 for League and Knockout).
    int getAdvancePerGroup() const;

    // Knockout rounds (0 for a League).
    int getKnockoutRounds() const;

private:
    void buildRoundRobin(int group, const std::vector<int> &members);
    void buildKnockout(int size);
    void seedKnockout(const std::vector<int> &seeds);
    void advance(const TournamentMatch &match);
    void fillKnockoutFromGroups();
    TournamentMatch *knockoutMatch(int round, int slot);

    TournamentSettings mSettings;
    int mPlayerCount = 0;
    std::vector<std::vector<int>> mGroups;
    std::vector<TournamentMatch> mMatches;
    int mKnockoutRounds = 0;
    int mKnockoutSize = 0;
};

} // namespace dartomat::core

#endif // DARTOMAT_CORE_TOURNAMENT_TOURNAMENT_H

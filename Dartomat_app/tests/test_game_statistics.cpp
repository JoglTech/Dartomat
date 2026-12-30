// Unit tests for storage/GameStatistics: the per-game-type figures on the
// statistics page. Matches are played through the real game rules exactly
// like GameController does it (misses fill up a turn on "Next"), saved as a
// GameResult and then evaluated.

#include <QCoreApplication>
#include <cmath>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include "core/game/Games.h"
#include "storage/Database.h"
#include "storage/GameStatistics.h"

using namespace dartomat::core;
using namespace dartomat::storage;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

constexpr int kAlice = 11;
constexpr int kBob = 22;

// A match recorded the way GameController records it.
class Match
{
public:
    Match(GameConfig config, std::vector<int> playerIds)
        : mGame(createGame(config.type))
    {
        std::vector<std::string> names;
        for (const int id : playerIds) {
            names.push_back(std::to_string(id));
        }
        mGame->startGame(names, config);
        mResult.config = config;
        mResult.playerIds = playerIds;
        mResult.setsWonByPlayer.assign(playerIds.size(), 0);
    }

    void dart(int sector, Ring ring)
    {
        const auto *x01 = dynamic_cast<const X01Game *>(mGame.get());
        RecordedThrow recorded;
        recorded.playerId = mResult.playerIds[mGame->getCurrentPlayerIndex()];
        recorded.setNumber = mGame->getCurrentSetNumber();
        recorded.legNumber = mGame->getCurrentLegNumberInSet();
        recorded.sector = sector;
        recorded.ring = ring;
        recorded.isCheckoutAttempt = x01 && x01->isCheckoutAttempt();
        const ThrowOutcome outcome = mGame->recordThrow(Dart(sector, ring));
        expect(outcome != ThrowOutcome::Ignored, "test script: every dart is accepted");
        recorded.isSuccessfulCheckout = x01 && outcome == ThrowOutcome::Checkout;
        mResult.throws.push_back(recorded);
    }

    // "Next": fill the turn up with misses and pass on.
    void next()
    {
        while (!mGame->isTurnComplete() && mGame->getState() == GameState::InProgress) {
            dart(0, Ring::Miss);
        }
        mGame->endTurn();
    }

    void misses()
    {
        next();
    }

    void nextLeg()
    {
        mGame->startNextLeg();
    }

    GameResult result(int winnerId) const
    {
        GameResult result = mResult;
        result.winnerPlayerId = winnerId;
        return result;
    }

    const Game &game() const
    {
        return *mGame;
    }

private:
    std::unique_ptr<Game> mGame;
    GameResult mResult;
};

GameConfig config(GameType type)
{
    GameConfig config;
    config.type = type;
    config.legsToWinSet = 1;
    config.setsToWinMatch = 1;
    return config;
}

const StatValue *find(const GameTypeStatistics &stats, const std::string &label)
{
    for (const StatValue &value : stats.values) {
        if (value.label == label) {
            return &value;
        }
    }
    expect(false, "statistics contain \"" + label + "\"");
    return nullptr;
}

bool has(const GameTypeStatistics &stats, const std::string &label, double expected)
{
    const StatValue *value = find(stats, label);
    return value && value->available && std::abs(value->value - expected) < 0.05;
}

bool missing(const GameTypeStatistics &stats, const std::string &label)
{
    const StatValue *value = find(stats, label);
    return value && !value->available;
}

void testX01()
{
    GameConfig cfg = config(GameType::X01);
    cfg.startingScore = 301;
    Match match(cfg, { kAlice, kBob });
    match.dart(20, Ring::Treble); // 180
    match.dart(20, Ring::Treble);
    match.dart(20, Ring::Treble);
    match.next();
    match.dart(1, Ring::Single); // Bob 3
    match.dart(1, Ring::Single);
    match.dart(1, Ring::Single);
    match.next();
    match.dart(20, Ring::Treble); // 121 checkout: T20 T19 D2
    match.dart(19, Ring::Treble);
    match.dart(2, Ring::Double);
    expect(match.game().getState() == GameState::MatchFinished, "x01: Alice checked out 121");

    const std::vector<GameResult> games { match.result(kAlice) };
    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::X01, kAlice, games);
    expect(alice.gamesPlayed == 1 && alice.gamesWon == 1 && alice.dartsThrown == 6, "x01: games and darts");
    expect(has(alice, "3-dart average", 150.5), "x01: 301 in 6 darts is a 150.5 average");
    expect(has(alice, "First 9 average", 150.5), "x01: first 9 average over the first three turns");
    expect(has(alice, "Highest checkout", 121), "x01: highest checkout is the turn's start score");
    expect(has(alice, "Best leg (darts)", 6), "x01: best leg in 6 darts");
    expect(has(alice, "180s", 1) && has(alice, "140+", 0) && has(alice, "100+", 1), "x01: 180 and 121 counted");
    expect(has(alice, "Checkout rate", 100.0), "x01: the one dart at a double finish hit");

    const GameTypeStatistics bob = computeGameTypeStatistics(GameType::X01, kBob, games);
    expect(bob.gamesWon == 0 && has(bob, "3-dart average", 3.0), "x01: Bob's average");
    expect(missing(bob, "Best leg (darts)") && missing(bob, "Highest checkout") && missing(bob, "Checkout rate"),
           "x01: nothing to show for legs Bob didn't win");
}

void testX01BustCountsAsZero()
{
    GameConfig cfg = config(GameType::X01);
    cfg.startingScore = 101;
    Match match(cfg, { kAlice, kBob });
    match.dart(20, Ring::Treble); // 41 left
    match.dart(20, Ring::Treble); // bust
    expect(match.game().isTurnComplete(), "x01 bust: the turn ends");
    match.next();
    match.misses(); // Bob

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::X01, kAlice, { match.result(0) });
    expect(alice.dartsThrown == 2, "x01 bust: two darts thrown");
    expect(has(alice, "3-dart average", 0.0) && has(alice, "100+", 0), "x01 bust: the turn scores nothing");
}

void testCricket()
{
    Match match(config(GameType::Cricket), { kAlice, kBob });
    match.dart(20, Ring::Treble);
    match.dart(20, Ring::Treble);
    match.dart(19, Ring::Single);
    match.next();
    match.misses();
    match.dart(25, Ring::InnerBull);
    match.dart(14, Ring::Treble); // not a cricket number
    match.dart(15, Ring::Double);
    match.next();

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Cricket, kAlice, { match.result(0) });
    expect(has(alice, "Marks per round", 5.5), "cricket: 11 marks in 6 darts");
    expect(has(alice, "Best round (marks)", 7) && has(alice, "5+ mark rounds", 1), "cricket: best round and 5+ rounds");
}

void testAroundTheClock()
{
    GameConfig cfg = config(GameType::AroundTheClock);
    cfg.aroundTheClockMode = AroundTheClockMode::Fast;
    cfg.aroundTheClockBull = false;
    Match match(cfg, { kAlice });
    const int trebles[] = { 1, 4, 7, 10, 13, 16, 19 };
    for (int i = 0; i < 7; ++i) {
        if (i > 0 && i % 3 == 0) {
            match.next();
        }
        match.dart(trebles[i], Ring::Treble);
    }
    expect(match.game().getState() == GameState::MatchFinished, "around the clock: fast trebles finish in 7 darts");

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::AroundTheClock, kAlice, { match.result(kAlice) });
    expect(has(alice, "Hit rate", 100.0) && has(alice, "Best leg (darts)", 7), "around the clock: hit rate, best leg");
    expect(has(alice, "Darts per leg won", 7.0) && has(alice, "Legs won", 1), "around the clock: legs won");

    Match slow(config(GameType::AroundTheClock), { kAlice, kBob });
    slow.dart(1, Ring::Single);
    slow.dart(2, Ring::Double);
    slow.dart(5, Ring::Single); // not the target
    slow.next();
    slow.misses();
    const GameTypeStatistics partial = computeGameTypeStatistics(GameType::AroundTheClock, kAlice, { slow.result(0) });
    expect(has(partial, "Hit rate", 200.0 / 3.0), "around the clock: 2 of 3 darts hit");
    expect(missing(partial, "Best leg (darts)"), "around the clock: no leg won yet");
}

void testShanghai()
{
    GameConfig cfg = config(GameType::Shanghai);
    cfg.rounds = 3;
    Match match(cfg, { kAlice });
    match.dart(1, Ring::Single);
    match.dart(1, Ring::Double);
    match.dart(1, Ring::Treble);
    expect(match.game().getState() == GameState::MatchFinished, "shanghai: single, double, treble win at once");

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Shanghai, kAlice, { match.result(kAlice) });
    expect(has(alice, "Shanghais", 1) && has(alice, "Best round", 6), "shanghai: counted, 6 points");
    expect(has(alice, "Points per round", 6.0) && has(alice, "Best game", 6), "shanghai: per round and best game");
}

void testHighscore()
{
    GameConfig cfg = config(GameType::Highscore);
    cfg.rounds = 2;
    Match match(cfg, { kAlice });
    match.dart(20, Ring::Treble);
    match.dart(20, Ring::Treble);
    match.dart(20, Ring::Treble);
    match.next();
    match.dart(1, Ring::Single);
    match.dart(1, Ring::Single);
    match.dart(1, Ring::Single);
    expect(match.game().getState() == GameState::MatchFinished, "highscore: over after 2 rounds");

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Highscore, kAlice, { match.result(kAlice) });
    expect(has(alice, "Points per round", 91.5) && has(alice, "Best round", 180), "highscore: per round, best round");
    expect(has(alice, "Best game", 183) && has(alice, "180s", 1), "highscore: best game, 180s");
}

void testElimination()
{
    GameConfig cfg = config(GameType::Elimination);
    cfg.checkoutRule = CheckoutRule::StraightOut;
    Match match(cfg, { kAlice, kBob });
    for (int turn = 0; turn < 2; ++turn) {
        match.dart(20, Ring::Treble);
        match.dart(20, Ring::Treble);
        match.dart(20, Ring::Treble); // the second time: 360 > 301, bust
        match.next();
        match.dart(20, Ring::Single);
        match.next();
    }

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Elimination, kAlice, { match.result(0) });
    expect(alice.dartsThrown == 6, "elimination: six darts");
    expect(has(alice, "3-dart average", 90.0) && has(alice, "Highest turn", 180), "elimination: the bust counts 0");
}

void testKiller()
{
    Match match(config(GameType::Killer), { kAlice, kBob });
    match.dart(5, Ring::Double);
    match.next();
    match.misses();
    match.dart(5, Ring::Single);
    match.next();

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Killer, kAlice, { match.result(0) });
    expect(alice.dartsThrown == 6 && has(alice, "Doubles hit", 100.0 / 6.0), "killer: 1 of 6 darts a double");
}

void testSplitscore()
{
    Match match(config(GameType::Splitscore), { kAlice });
    match.dart(15, Ring::Single); // round 1: 15 -> 55
    match.next();
    for (int round = 2; round <= 9; ++round) {
        match.misses(); // halved every time
    }
    expect(match.game().getState() == GameState::MatchFinished, "splitscore: over after 9 rounds");

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Splitscore, kAlice, { match.result(kAlice) });
    const int finalScore = match.game().getPlayers()[0].getScore();
    expect(has(alice, "Hit rate", 100.0 / 27.0), "splitscore: 1 of 27 darts on target");
    expect(has(alice, "Times halved", 8), "splitscore: halved in every round without a hit");
    expect(has(alice, "Best score", finalScore) && has(alice, "Average score", finalScore),
           "splitscore: final score");
}

void testBobs27()
{
    Match match(config(GameType::Bobs27), { kAlice });
    match.dart(1, Ring::Double); // 29
    match.dart(1, Ring::Double); // 31
    match.next();
    for (int round = 2; round <= 21; ++round) {
        match.misses();
        if (match.game().getState() != GameState::InProgress) {
            break;
        }
    }
    expect(match.game().getState() == GameState::MatchFinished, "bob's 27: over once out");
    const int finalScore = match.game().getPlayers()[0].getScore();
    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::Bobs27, kAlice, { match.result(kAlice) });
    expect(finalScore <= 0 && has(alice, "Best score", finalScore), "bob's 27: the final score");
    expect(has(alice, "Doubles hit", 200.0 / alice.dartsThrown), "bob's 27: 2 doubles hit");
    expect(has(alice, "Games finished", 0), "bob's 27: out, not finished");
}

void testCheckout121()
{
    GameConfig cfg = config(GameType::Checkout121);
    cfg.rounds = 6;
    Match match(cfg, { kAlice });
    match.dart(20, Ring::Treble); // 61
    match.dart(11, Ring::Treble); // 28
    match.next();
    match.dart(14, Ring::Double); // checked out 121
    match.next();
    match.misses();               // the try at 122: three turns
    match.misses();
    match.misses();
    match.dart(20, Ring::Treble); // the try at 121 again
    match.next();
    expect(match.game().getState() == GameState::MatchFinished, "121: over after 6 turns");

    const GameTypeStatistics alice
        = computeGameTypeStatistics(GameType::Checkout121, kAlice, { match.result(kAlice) });
    expect(has(alice, "Checkouts", 1) && has(alice, "Highest checkout", 121), "121: one checkout, of 121");
    expect(has(alice, "Success rate", 50.0), "121: one try made, one missed (the last one isn't over)");
}

void testTrendAndHits()
{
    GameConfig cfg = config(GameType::X01);
    cfg.startingScore = 301;
    std::vector<GameResult> games;
    for (int i = 0; i < 2; ++i) {
        Match match(cfg, { kAlice, kBob });
        match.dart(20, Ring::Treble);
        match.dart(i == 0 ? 20 : 1, Ring::Single);
        match.dart(0, Ring::Miss);
        GameResult result = match.result(0);
        result.id = i + 1;
        games.push_back(result);
    }
    const Trend trend = computeTrend(GameType::X01, kAlice, games);
    expect(trend.label == "3-dart average" && trend.points.size() == 2, "trend: one point per game");
    expect(trend.points.size() == 2 && std::abs(trend.points[0].value - 80) < 0.05
               && std::abs(trend.points[1].value - 61) < 0.05 && trend.points[1].gameId == 2,
           "trend: each game's own average, in order");

    const std::vector<int> hits = countHitsByNumber(GameType::X01, kAlice, games);
    expect(hits.size() == 22 && hits[19] == 3 && hits[0] == 1 && hits[21] == 2, "hits: by number, misses last");
}

void testFavouriteDouble()
{
    GameConfig cfg = config(GameType::X01);
    cfg.startingScore = 32;
    cfg.legsToWinSet = 2;
    Match match(cfg, { kAlice });
    match.dart(16, Ring::Double);
    match.nextLeg();
    match.dart(16, Ring::Double);
    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::X01, kAlice, { match.result(kAlice) });
    expect(has(alice, "Favourite double", 16), "x01: D16 won both legs");
}

void testOnlyTheRequestedTypeCounts()
{
    Match cricket(config(GameType::Cricket), { kAlice, kBob });
    cricket.dart(20, Ring::Treble);
    GameConfig cfg = config(GameType::X01);
    Match x01(cfg, { kAlice, kBob });
    x01.dart(20, Ring::Single);

    const GameTypeStatistics stats
        = computeGameTypeStatistics(GameType::Cricket, kAlice, { cricket.result(0), x01.result(0) });
    expect(stats.gamesPlayed == 1 && stats.dartsThrown == 1, "only games of the requested type count");
}

void testUnreplayableGameStillCountsDarts()
{
    Match match(config(GameType::X01), { kAlice, kBob });
    match.dart(20, Ring::Single);
    match.next();
    match.misses();
    GameResult broken = match.result(0);
    broken.throws[0].playerId = kBob; // doesn't fit the turn order any more

    const GameTypeStatistics alice = computeGameTypeStatistics(GameType::X01, kAlice, { broken });
    expect(alice.gamesPlayed == 1 && alice.dartsThrown == 2, "a broken game still counts as played");
    expect(missing(alice, "3-dart average"), "a broken game isn't replayed");
}

void testDatabaseRoundTrip()
{
    Database db;
    expect(db.open(":memory:"), "database opens");
    const int alice = db.addPlayer("Alice");
    const int bob = db.addPlayer("Bob");
    const int carol = db.addPlayer("Carol");

    GameConfig cfg = config(GameType::Highscore);
    cfg.rounds = 1;
    Match match(cfg, { alice, bob });
    match.dart(20, Ring::Treble);
    match.next();
    match.dart(20, Ring::Single);
    match.next();
    expect(match.game().getState() == GameState::MatchFinished, "db: one-round highscore is over");
    expect(db.saveCompletedGame(match.result(alice)) > 0, "db: game saved");

    const std::vector<GameResult> games = db.getPlayerGames(alice);
    expect(games.size() == 1 && db.getPlayerGames(carol).empty(), "db: games of a player");
    const GameTypeStatistics stats = computeGameTypeStatistics(GameType::Highscore, alice, games);
    expect(stats.gamesWon == 1 && has(stats, "Best round", 60) && has(stats, "Best game", 60),
           "db: statistics from saved games");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testX01();
    testX01BustCountsAsZero();
    testCricket();
    testAroundTheClock();
    testShanghai();
    testHighscore();
    testElimination();
    testKiller();
    testSplitscore();
    testBobs27();
    testCheckout121();
    testTrendAndHits();
    testFavouriteDouble();
    testOnlyTheRequestedTypeCounts();
    testUnreplayableGameStillCountsDarts();
    testDatabaseRoundTrip();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}

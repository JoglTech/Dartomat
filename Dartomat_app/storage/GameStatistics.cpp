#include "storage/GameStatistics.h"

#include <algorithm>
#include <array>
#include <memory>

#include "core/game/Games.h"

namespace dartomat::storage {

namespace {

using core::Dart;
using core::GameState;
using core::GameType;
using core::Ring;

// One of the player's turns, as replayed.
struct TurnRecord
{
    int legTurn = 0; // 1 = the player's first turn of the leg
    int round = 0;   // the game's round number
    std::vector<Dart> darts;
    std::vector<int> scoreAfterDart; // the player's score after each dart
    int scoreBefore = 0;
    int scoreAfter = 0;
    bool bust = false;
    bool wonLeg = false; // this turn's last dart won the leg
};

// One leg, from the player's point of view.
struct LegRecord
{
    int darts = 0;
    bool won = false;
    int finalScore = 0;
};

struct Replay
{
    std::vector<TurnRecord> turns;
    std::vector<LegRecord> legs;
};

// Replays game through its rules. Returns false if the stored throws don't
// fit the rules' turn order (then the partial replay must not be used).
bool replayGame(const GameResult &game, int playerId, Replay &replay)
{
    const auto found = std::find(game.playerIds.begin(), game.playerIds.end(), playerId);
    if (found == game.playerIds.end()) {
        return false;
    }
    const int me = static_cast<int>(found - game.playerIds.begin());

    std::unique_ptr<core::Game> rules = core::createGame(game.config.type);
    std::vector<std::string> names;
    for (std::size_t i = 0; i < game.playerIds.size(); ++i) {
        names.push_back(std::to_string(i + 1));
    }
    rules->startGame(names, game.config);
    if (rules->getState() != GameState::InProgress) {
        return false;
    }

    const auto score = [&] { return rules->getPlayers()[me].getScore(); };

    Replay result;
    TurnRecord turn;
    bool turnOpen = false;
    int legDarts = 0;
    int legTurns = 0;

    for (const RecordedThrow &recorded : game.throws) {
        if (rules->getState() == GameState::LegFinished || rules->getState() == GameState::SetFinished) {
            rules->startNextLeg();
        }
        if (rules->getState() != GameState::InProgress) {
            return false; // throws after the match was over
        }
        if (rules->isTurnComplete()) {
            rules->endTurn();
        }

        const int current = rules->getCurrentPlayerIndex();
        if (game.playerIds[current] != recorded.playerId) {
            return false;
        }
        if (current == me && !turnOpen) {
            turn = TurnRecord {};
            turn.legTurn = ++legTurns;
            turn.round = rules->getRound();
            turn.scoreBefore = score();
            turnOpen = true;
        }

        const Dart dart(recorded.sector, recorded.ring);
        if (rules->recordThrow(dart) == core::ThrowOutcome::Ignored) {
            return false;
        }
        const bool legOver = rules->getState() != GameState::InProgress;
        const bool iWon = legOver && !rules->isLastLegDrawn() && rules->getLastLegWinnerIndex() == me;

        if (current == me) {
            turn.darts.push_back(dart);
            turn.scoreAfterDart.push_back(score());
            ++legDarts;
        }
        if (turnOpen && (rules->isTurnComplete() || legOver)) {
            turn.scoreAfter = score();
            turn.bust = rules->isTurnBust();
            turn.wonLeg = iWon && current == me;
            result.turns.push_back(turn);
            turnOpen = false;
        }
        if (legOver) {
            result.legs.push_back(LegRecord { legDarts, iWon, score() });
            legDarts = 0;
            legTurns = 0;
        }
    }

    replay.turns.insert(replay.turns.end(), result.turns.begin(), result.turns.end());
    replay.legs.insert(replay.legs.end(), result.legs.begin(), result.legs.end());
    return true;
}

int rawPoints(const std::vector<Dart> &darts)
{
    int points = 0;
    for (const Dart &dart : darts) {
        points += dart.getPoints();
    }
    return points;
}

int cricketMarks(const Dart &dart)
{
    if (dart.getRing() == Ring::OuterBull) {
        return 1;
    }
    if (dart.getRing() == Ring::InnerBull) {
        return 2;
    }
    return dart.getSector() >= 15 && dart.getSector() <= 20 ? core::segmentMultiplier(dart) : 0;
}

StatValue makeValue(const char *label, double value, StatValue::Format format, bool available = true)
{
    return StatValue { label, available ? value : 0.0, format, available };
}

StatValue ratio(const char *label, double part, double whole, double scale, StatValue::Format format)
{
    return makeValue(label, whole > 0 ? part / whole * scale : 0.0, format, whole > 0);
}

// The best (max or min) of values, or "not available" if there are none.
StatValue best(const char *label, const std::vector<int> &values, bool highest)
{
    if (values.empty()) {
        return makeValue(label, 0, StatValue::Format::Count, false);
    }
    const auto it = highest ? std::max_element(values.begin(), values.end())
                            : std::min_element(values.begin(), values.end());
    return makeValue(label, *it, StatValue::Format::Count);
}

int countTurns(const Replay &replay, int minPoints, int maxPoints)
{
    return static_cast<int>(std::count_if(replay.turns.begin(), replay.turns.end(), [&](const TurnRecord &turn) {
        const int points = turn.scoreBefore - turn.scoreAfter;
        return points >= minPoints && points <= maxPoints;
    }));
}

// Points the turn added (counting-up games); 0 for a bust.
int gained(const TurnRecord &turn)
{
    return turn.scoreAfter - turn.scoreBefore;
}

std::vector<int> wonLegDarts(const Replay &replay)
{
    std::vector<int> darts;
    for (const LegRecord &leg : replay.legs) {
        if (leg.won) {
            darts.push_back(leg.darts);
        }
    }
    return darts;
}

std::vector<int> finalScores(const Replay &replay)
{
    std::vector<int> scores;
    for (const LegRecord &leg : replay.legs) {
        scores.push_back(leg.finalScore);
    }
    return scores;
}

int replayDarts(const Replay &replay)
{
    int darts = 0;
    for (const TurnRecord &turn : replay.turns) {
        darts += static_cast<int>(turn.darts.size());
    }
    return darts;
}

// The double most often used to win an X01 leg.
StatValue favouriteDouble(const std::vector<RecordedThrow> &throws)
{
    std::array<int, 26> counts {};
    for (const RecordedThrow &recorded : throws) {
        if (!recorded.isSuccessfulCheckout) {
            continue;
        }
        const int number = recorded.ring == Ring::InnerBull ? 25 : recorded.sector;
        if (number >= 1 && number <= 25) {
            ++counts[static_cast<std::size_t>(number)];
        }
    }
    const auto most = std::max_element(counts.begin(), counts.end());
    return makeValue("Favourite double", static_cast<double>(most - counts.begin()), StatValue::Format::Double,
                     *most > 0);
}

void addX01(const Replay &replay, const std::vector<RecordedThrow> &throws, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    int points = 0;
    int firstNinePoints = 0;
    int firstNineDarts = 0;
    std::vector<int> checkouts;
    for (const TurnRecord &turn : replay.turns) {
        const int turnScore = turn.scoreBefore - turn.scoreAfter;
        points += turnScore;
        if (turn.legTurn <= 3) {
            firstNinePoints += turnScore;
            firstNineDarts += static_cast<int>(turn.darts.size());
        }
        if (turn.wonLeg) {
            checkouts.push_back(turn.scoreBefore);
        }
    }
    int attempts = 0;
    int hits = 0;
    for (const RecordedThrow &recorded : throws) {
        attempts += recorded.isCheckoutAttempt ? 1 : 0;
        hits += recorded.isSuccessfulCheckout ? 1 : 0;
    }

    values.push_back(ratio("3-dart average", points, replayDarts(replay), 3.0, F::Decimal));
    values.push_back(ratio("First 9 average", firstNinePoints, firstNineDarts, 3.0, F::Decimal));
    values.push_back(ratio("Checkout rate", hits, attempts, 100.0, F::Percent));
    values.push_back(best("Highest checkout", checkouts, true));
    values.push_back(favouriteDouble(throws));
    values.push_back(best("Best leg (darts)", wonLegDarts(replay), false));
    values.push_back(makeValue("180s", countTurns(replay, 180, 180), F::Count));
    values.push_back(makeValue("140+", countTurns(replay, 140, 179), F::Count));
    values.push_back(makeValue("100+", countTurns(replay, 100, 139), F::Count));
}

void addCricket(const Replay &replay, const std::vector<Dart> &darts, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    int marks = 0;
    for (const Dart &dart : darts) {
        marks += cricketMarks(dart);
    }
    std::vector<int> turnMarks;
    for (const TurnRecord &turn : replay.turns) {
        int sum = 0;
        for (const Dart &dart : turn.darts) {
            sum += cricketMarks(dart);
        }
        turnMarks.push_back(sum);
    }
    const auto atLeast = [&](int minimum) {
        return static_cast<int>(std::count_if(turnMarks.begin(), turnMarks.end(), [&](int m) { return m >= minimum; }));
    };

    values.push_back(ratio("Marks per round", marks, static_cast<double>(darts.size()), 3.0, F::Decimal));
    values.push_back(best("Best round (marks)", turnMarks, true));
    values.push_back(makeValue("5+ mark rounds", atLeast(5), F::Count));
    values.push_back(makeValue("Legs won", static_cast<double>(wonLegDarts(replay).size()), F::Count));
}

void addAroundTheClock(const Replay &replay, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    int hits = 0;
    for (const TurnRecord &turn : replay.turns) {
        int previous = turn.scoreBefore;
        for (const int after : turn.scoreAfterDart) {
            hits += after > previous ? 1 : 0;
            previous = after;
        }
    }
    const std::vector<int> legDarts = wonLegDarts(replay);
    int legDartSum = 0;
    for (const int darts : legDarts) {
        legDartSum += darts;
    }

    values.push_back(ratio("Hit rate", hits, replayDarts(replay), 100.0, F::Percent));
    values.push_back(best("Best leg (darts)", legDarts, false));
    values.push_back(ratio("Darts per leg won", legDartSum, static_cast<double>(legDarts.size()), 1.0, F::Decimal));
    values.push_back(makeValue("Legs won", static_cast<double>(legDarts.size()), F::Count));
}

// Points per round, best round and best game of a counting-up game.
void addRoundScores(const Replay &replay, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    int points = 0;
    std::vector<int> turnPoints;
    for (const TurnRecord &turn : replay.turns) {
        points += gained(turn);
        turnPoints.push_back(gained(turn));
    }
    values.push_back(ratio("Points per round", points, static_cast<double>(replay.turns.size()), 1.0, F::Decimal));
    values.push_back(best("Best round", turnPoints, true));
    values.push_back(best("Best game", finalScores(replay), true));
}

void addShanghai(const Replay &replay, std::vector<StatValue> &values)
{
    addRoundScores(replay, values);
    int shanghais = 0;
    for (const TurnRecord &turn : replay.turns) {
        bool single = false;
        bool doubleHit = false;
        bool treble = false;
        for (const Dart &dart : turn.darts) {
            if (dart.getSector() == turn.round) {
                single = single || dart.getRing() == Ring::Single;
                doubleHit = doubleHit || dart.getRing() == Ring::Double;
                treble = treble || dart.getRing() == Ring::Treble;
            }
        }
        shanghais += single && doubleHit && treble ? 1 : 0;
    }
    values.push_back(makeValue("Shanghais", shanghais, StatValue::Format::Count));
}

void addElimination(const Replay &replay, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    // Raw points of the turns that counted: knock-backs by others don't
    // say anything about the player's own throwing.
    int points = 0;
    std::vector<int> turnPoints;
    for (const TurnRecord &turn : replay.turns) {
        const int turnScore = turn.bust ? 0 : rawPoints(turn.darts);
        points += turnScore;
        turnPoints.push_back(turnScore);
    }
    values.push_back(ratio("3-dart average", points, replayDarts(replay), 3.0, F::Decimal));
    values.push_back(best("Highest turn", turnPoints, true));
    values.push_back(makeValue("Legs won", static_cast<double>(wonLegDarts(replay).size()), F::Count));
}

void addHighscore(const Replay &replay, std::vector<StatValue> &values)
{
    addRoundScores(replay, values);
    const int maximums = static_cast<int>(std::count_if(
        replay.turns.begin(), replay.turns.end(), [](const TurnRecord &turn) { return gained(turn) == 180; }));
    values.push_back(makeValue("180s", maximums, StatValue::Format::Count));
}

void addKiller(const std::vector<Dart> &darts, std::vector<StatValue> &values)
{
    const int doubles = static_cast<int>(
        std::count_if(darts.begin(), darts.end(), [](const Dart &dart) { return dart.getRing() == Ring::Double; }));
    values.push_back(ratio("Doubles hit", doubles, static_cast<double>(darts.size()), 100.0, StatValue::Format::Percent));
}

void addSplitscore(const Replay &replay, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    int onTarget = 0;
    int halved = 0;
    for (const TurnRecord &turn : replay.turns) {
        int hits = 0;
        for (const Dart &dart : turn.darts) {
            hits += core::SplitscoreGame::isOnTarget(turn.round, dart) ? 1 : 0;
        }
        onTarget += hits;
        halved += hits == 0 ? 1 : 0;
    }
    const std::vector<int> scores = finalScores(replay);
    int scoreSum = 0;
    for (const int score : scores) {
        scoreSum += score;
    }

    values.push_back(ratio("Hit rate", onTarget, replayDarts(replay), 100.0, F::Percent));
    values.push_back(best("Best score", scores, true));
    values.push_back(ratio("Average score", scoreSum, static_cast<double>(scores.size()), 1.0, F::Decimal));
    values.push_back(makeValue("Times halved", halved, F::Count));
}

void addBobs27(const Replay &replay, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    int hits = 0;
    for (const TurnRecord &turn : replay.turns) {
        const int round = std::min(turn.round, core::Bobs27Game::kRounds);
        for (const Dart &dart : turn.darts) {
            hits += core::Bobs27Game::isOnTarget(round, dart) ? 1 : 0;
        }
    }
    const std::vector<int> scores = finalScores(replay);
    int scoreSum = 0;
    int survived = 0;
    for (const int score : scores) {
        scoreSum += score;
        survived += score > 0 ? 1 : 0;
    }
    values.push_back(ratio("Doubles hit", hits, replayDarts(replay), 100.0, F::Percent));
    values.push_back(best("Best score", scores, true));
    values.push_back(ratio("Average score", scoreSum, static_cast<double>(scores.size()), 1.0, F::Decimal));
    values.push_back(makeValue("Games finished", survived, F::Count));
}

void addCheckout121(const Replay &replay, std::vector<StatValue> &values)
{
    using F = StatValue::Format;
    // The tries, followed through the turns as the game does.
    int target = core::Checkout121Game::kStartTarget;
    int visit = 0;
    int checkouts = 0;
    int missed = 0;
    std::vector<int> checkedOut;
    for (const TurnRecord &turn : replay.turns) {
        if (turn.legTurn == 1) {
            target = core::Checkout121Game::kStartTarget;
            visit = 0;
        }
        ++visit;
        int before = turn.scoreBefore;
        bool success = false;
        for (std::size_t i = 0; i < turn.darts.size(); ++i) {
            if (turn.darts[i].isDouble() && before == turn.darts[i].getPoints()) {
                success = true;
                break;
            }
            before = turn.scoreAfterDart[i];
        }
        if (success) {
            ++checkouts;
            checkedOut.push_back(target);
            ++target;
            visit = 0;
        } else if (visit >= core::Checkout121Game::kVisitsPerTry) {
            ++missed;
            target = std::max(core::Checkout121Game::kStartTarget, target - 1);
            visit = 0;
        }
    }
    values.push_back(ratio("Success rate", checkouts, checkouts + missed, 100.0, F::Percent));
    values.push_back(makeValue("Checkouts", checkouts, F::Count));
    values.push_back(best("Highest checkout", checkedOut, true));
}

} // namespace

GameTypeStatistics computeGameTypeStatistics(GameType type, int playerId, const std::vector<GameResult> &games)
{
    GameTypeStatistics stats;
    stats.type = type;

    Replay replay;
    std::vector<Dart> darts;            // all the player's darts, replayable or not
    std::vector<RecordedThrow> throws;  // the same, as stored
    for (const GameResult &game : games) {
        if (game.config.type != type) {
            continue;
        }
        ++stats.gamesPlayed;
        stats.gamesWon += game.winnerPlayerId == playerId ? 1 : 0;
        for (const RecordedThrow &recorded : game.throws) {
            if (recorded.playerId == playerId) {
                darts.emplace_back(recorded.sector, recorded.ring);
                throws.push_back(recorded);
            }
        }
        // Killer's numbers are drawn at random and not stored, so its games
        // can't be replayed; its figures come from the darts alone.
        if (type != GameType::Killer) {
            replayGame(game, playerId, replay);
        }
    }
    stats.dartsThrown = static_cast<int>(darts.size());

    switch (type) {
    case GameType::X01:
        addX01(replay, throws, stats.values);
        break;
    case GameType::Cricket:
        addCricket(replay, darts, stats.values);
        break;
    case GameType::AroundTheClock:
        addAroundTheClock(replay, stats.values);
        break;
    case GameType::Shanghai:
        addShanghai(replay, stats.values);
        break;
    case GameType::Elimination:
        addElimination(replay, stats.values);
        break;
    case GameType::Highscore:
        addHighscore(replay, stats.values);
        break;
    case GameType::Killer:
        addKiller(darts, stats.values);
        break;
    case GameType::Splitscore:
        addSplitscore(replay, stats.values);
        break;
    case GameType::Bobs27:
        addBobs27(replay, stats.values);
        break;
    case GameType::Checkout121:
        addCheckout121(replay, stats.values);
        break;
    }
    return stats;
}

Trend computeTrend(GameType type, int playerId, const std::vector<GameResult> &games)
{
    Trend trend;
    for (const GameResult &game : games) {
        if (game.config.type != type) {
            continue;
        }
        const GameTypeStatistics stats = computeGameTypeStatistics(type, playerId, { game });
        if (stats.values.empty()) {
            continue;
        }
        const StatValue &first = stats.values.front();
        trend.label = first.label;
        trend.format = first.format;
        if (first.available) {
            trend.points.push_back(TrendPoint { game.id, game.playedAt, first.value });
        }
    }
    return trend;
}

std::vector<int> countHitsByNumber(GameType type, int playerId, const std::vector<GameResult> &games)
{
    std::vector<int> counts(22, 0);
    for (const GameResult &game : games) {
        if (game.config.type != type) {
            continue;
        }
        for (const RecordedThrow &recorded : game.throws) {
            if (recorded.playerId != playerId) {
                continue;
            }
            if (recorded.ring == Ring::Miss) {
                ++counts[21];
            } else if (recorded.ring == Ring::OuterBull || recorded.ring == Ring::InnerBull) {
                ++counts[20];
            } else if (recorded.sector >= 1 && recorded.sector <= 20) {
                ++counts[static_cast<std::size_t>(recorded.sector - 1)];
            }
        }
    }
    return counts;
}

} // namespace dartomat::storage

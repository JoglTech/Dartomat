#ifndef DARTOMAT_CORE_GAME_GAMES_H
#define DARTOMAT_CORE_GAME_GAMES_H

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "core/game/Game.h"

// The rules of every game the app offers. Each class only describes what a
// dart and the end of a turn do; turns, legs, sets and undo are Game's.

namespace dartomat::core {

// --- X01 -------------------------------------------------------------------
// Count down from the starting score to exactly 0. Optional double/master
// in (darts before the opening double/treble don't count) and straight/
// double/master out. Going below 0, landing on 0 without a valid finish,
// or leaving 1 when a double/treble is needed is a bust: the whole turn's
// score (and an opening made in it) is void.
struct X01Rules
{
    std::vector<bool> checkedIn;
    bool checkedInAtTurnStart = false;

    // For the 3-dart averages, per player: points scored and darts thrown
    // in this leg and in the whole match. A bust takes its turn's points
    // back; its darts still count.
    std::vector<int> legPoints;
    std::vector<int> legDarts;
    std::vector<int> matchPoints;
    std::vector<int> matchDarts;
};

class X01Game : public GameWithRules<X01Rules>
{
public:
    GameType getType() const override;
    std::string getPlayerDetail(int playerIndex) const override;
    std::string getTargetText() const override;

    bool isCheckedIn(int playerIndex) const;

    // 3-dart averages so far (points per dart x 3), live while a turn is
    // being thrown; 0 before the first dart.
    double getLegAverage(int playerIndex) const;
    double getMatchAverage(int playerIndex) const;
    int getLegDarts(int playerIndex) const;
    int getMatchDarts(int playerIndex) const;

    // Whether the current player's next dart can finish the leg (for the
    // checkout statistics).
    bool isCheckoutAttempt() const;

    // Whether a remaining score of exactly `score` can be finished with a
    // single dart under `rule` (e.g. 40 -> D20 under double out).
    static bool canFinishWithOneDart(int score, CheckoutRule rule);

protected:
    void onLegStart() override;
    void onTurnStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;

private:
    ThrowOutcome scoreDart(const Dart &dart);
};

// --- Cricket ---------------------------------------------------------------
// 15-20 and the bull. A single is one mark, a double two, a treble three
// (outer bull one, inner bull two); three marks close a number. Standard:
// further hits on a closed number score its value as long as an opponent
// hasn't closed it; the first to close everything with at least as many
// points as everyone else wins. Cut-throat: those points go to every
// opponent who hasn't closed the number, and the lowest score wins.
// No score: the first to close everything wins.
struct CricketRules
{
    static constexpr int kTargets = 7; // 15..20, bull
    std::vector<std::array<int, kTargets>> marks;
};

class CricketGame : public GameWithRules<CricketRules>
{
public:
    static constexpr std::array<int, CricketRules::kTargets> kNumbers { 15, 16, 17, 18, 19, 20, 25 };

    GameType getType() const override;
    std::string getScoreText(int playerIndex) const override;
    std::string getPlayerDetail(int playerIndex) const override;

    // Marks (0-3) of a player on target 0..6 (15..20, bull).
    int getMarks(int playerIndex, int target) const;
    bool hasClosedAll(int playerIndex) const;
    // Every player has closed the target: further hits do nothing.
    bool isTargetDead(int target) const;

protected:
    void onLegStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;

private:
    bool hasWon(int playerIndex) const;
};

// --- Around the Clock ------------------------------------------------------
// Hit 1 to 20 in order (then the bull, if enabled). Only the current
// target counts; the mode decides which segments count and whether
// doubles/trebles move on two/three numbers. The first to finish wins.
struct AroundTheClockRules
{
    std::vector<int> progress; // targets done per player
};

class AroundTheClockGame : public GameWithRules<AroundTheClockRules>
{
public:
    GameType getType() const override;
    std::string getScoreText(int playerIndex) const override;
    std::string getPlayerDetail(int playerIndex) const override;
    std::string getTargetText() const override;

    int getTargetCount() const;
    // The number the player aims at next (25 = bull), 0 once finished.
    int getNextTarget(int playerIndex) const;

protected:
    void onLegStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
};

// --- Shanghai --------------------------------------------------------------
// Round n targets the number n (7 rounds by default, up to 20). Only that
// number scores: single, double or treble of it. Hitting its single,
// double and treble in one turn ("Shanghai") wins the leg at once;
// otherwise the highest score after the last round wins (tie: a draw).
struct ShanghaiRules
{
    bool single = false;
    bool doubleHit = false;
    bool treble = false;
};

class ShanghaiGame : public GameWithRules<ShanghaiRules>
{
public:
    GameType getType() const override;
    std::string getTargetText() const override;
    int getRoundLimit() const override;

protected:
    void onLegStart() override;
    void onTurnStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
    void onTurnComplete() override;
};

// --- Elimination -----------------------------------------------------------
// Count up from 0 to exactly the target score (301 by default), with an
// optional double/master out. Going over is a bust (back to the score
// before the turn). A dart that brings you to exactly an opponent's score
// sends that opponent back to 0. The first to reach the target wins.
class EliminationGame : public GameWithRules<int>
{
public:
    GameType getType() const override;
    std::string getPlayerDetail(int playerIndex) const override;

protected:
    void onLegStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
};

// --- Highscore -------------------------------------------------------------
// The most points after a fixed number of rounds (10 by default) wins.
class HighscoreGame : public GameWithRules<int>
{
public:
    GameType getType() const override;
    int getRoundLimit() const override;

protected:
    void onLegStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
    void onTurnComplete() override;
};

// --- Killer ----------------------------------------------------------------
// Every player gets a different number. Hitting the double of your own
// number makes you a killer. A killer who hits another player's double
// takes one of their lives (3 by default); a killer hitting their own
// double loses a life. Players without lives are out; the last one left
// wins. At least two players.
struct KillerRules
{
    std::vector<int> numbers;
    std::vector<int> lives;
    std::vector<bool> killer;
};

class KillerGame : public GameWithRules<KillerRules>
{
public:
    GameType getType() const override;
    int getMinPlayers() const override;
    // "♥ 3": the lives left.
    std::string getScoreText(int playerIndex) const override;
    std::string getPlayerDetail(int playerIndex) const override;
    std::string getTargetText() const override;
    bool isPlayerOut(int playerIndex) const override;

    int getNumber(int playerIndex) const;
    int getLives(int playerIndex) const;
    bool isKiller(int playerIndex) const;

    // Seeds the number draw (tests); 0 = random.
    void setSeed(unsigned seed);

protected:
    void onLegStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;

private:
    unsigned mSeed = 0;
};

// --- Splitscore ------------------------------------------------------------
// Everybody starts with 40 points. Nine rounds with a target each: 15, 16,
// any double, 17, 18, any treble, 19, 20, bull. Every dart on the target
// adds its points; a turn without a single hit on the target halves the
// score (rounded down). The highest score after the bull round wins.
struct SplitscoreRules
{
    bool hit = false;
};

class SplitscoreGame : public GameWithRules<SplitscoreRules>
{
public:
    static constexpr int kStartScore = 40;

    GameType getType() const override;
    std::string getTargetText() const override;
    int getRoundLimit() const override;

    static bool isOnTarget(int round, const Dart &dart);
    static std::string targetName(int round);

protected:
    void onLegStart() override;
    void onTurnStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
    void onTurnComplete() override;
};

// --- Bob's 27 (training) --------------------------------------------------
// Practice on the doubles, by Bob Anderson. Everybody starts with 27 points.
// Round n aims at double n (D1 to D20), the 21st at the bull (double bull,
// 50). Every dart on the target double adds its points; a turn without one
// takes the double's points away. Whoever drops to 0 or below is out. After
// the bull round (or once everybody is out) the highest score wins.
struct Bobs27Rules
{
    bool hit = false; // the target was hit in this turn
    std::vector<bool> out;
};

class Bobs27Game : public GameWithRules<Bobs27Rules>
{
public:
    static constexpr int kStartScore = 27;
    static constexpr int kRounds = 21;

    GameType getType() const override;
    std::string getPlayerDetail(int playerIndex) const override;
    bool isPlayerOut(int playerIndex) const override;
    std::string getTargetText() const override;
    int getRoundLimit() const override;

    // The points of round's target double (2..40, 50 for the bull).
    static int targetPoints(int round);
    static bool isOnTarget(int round, const Dart &dart);

protected:
    void onLegStart() override;
    void onTurnStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
    void onTurnComplete() override;

private:
    void finishIfOver();
};

// --- 121 Checkout (training) ----------------------------------------------
// Practice for finishing. Everybody starts with the target 121 and has 9
// darts (3 turns) to check it out with a double (X01 rules: below 0, 1 left
// or 0 without a double is a bust and voids that turn). Checked out: the
// next target is one higher. Not within the 9 darts: one lower, but never
// below 121. A score shows what is left of the current target. After the
// rounds (turns, 30 by default) the most checkouts win, then the highest
// target checked out.
struct Checkout121Rules
{
    std::vector<int> target;
    std::vector<int> visit; // turns of the current try so far (0-3)
    std::vector<int> checkouts;
    std::vector<int> bestTarget; // highest target checked out, 0 if none
};

class Checkout121Game : public GameWithRules<Checkout121Rules>
{
public:
    static constexpr int kStartTarget = 121;
    static constexpr int kVisitsPerTry = 3;

    GameType getType() const override;
    std::string getPlayerDetail(int playerIndex) const override;
    std::string getTargetText() const override;
    int getRoundLimit() const override;

    int getTarget(int playerIndex) const;
    int getCheckouts(int playerIndex) const;
    int getBestTarget(int playerIndex) const;

protected:
    void onLegStart() override;
    void onTurnStart() override;
    ThrowOutcome applyDart(const Dart &dart) override;
    void onTurnComplete() override;

private:
    int findWinner() const;
};

// --- Factory and names ----------------------------------------------------
std::unique_ptr<Game> createGame(GameType type);
std::string gameName(GameType type);
bool isValidGameType(int value);

// The ring of a dart counted as single/double/treble for "segment" games;
// 0 for misses and the bull.
int segmentMultiplier(const Dart &dart);

} // namespace dartomat::core

#endif // DARTOMAT_CORE_GAME_GAMES_H

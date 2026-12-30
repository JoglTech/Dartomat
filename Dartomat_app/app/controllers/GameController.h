#ifndef DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <memory>
#include <QtQmlIntegration/qqmlintegration.h>
#include <vector>

#include "core/game/BullOff.h"
#include "core/game/Dart.h"
#include "core/game/Games.h"
#include "core/game/GameState.h"
#include "core/scoring/ScoringEngine.h"
#include "storage/Database.h"

class QQmlEngine;
class QJSEngine;

namespace dartomat::app {

// Bridges QML to the running core::Game (any of the games) and is the
// single entry point for hits,
// whether they come from the board (main.cpp connects
// DeviceController::hitReceived to recordHit()) or are entered by hand.
//
// Responsibilities beyond wrapping GameEngine:
//  - validates raw hits via core::ScoringEngine before they reach the
//    engine (the one-way pipeline from Phases 2-4);
//  - keeps the full match's throw log, since the game only remembers the
//    current leg, and flags each X01 throw as checkout attempt/success for
//    the statistics;
//  - saves the match to the Database -- but only after the user confirmed
//    the result with confirmMatchResult(). Until then the finishing throw
//    can still be undone (e.g. the board mis-detected the checkout dart).
//    After confirming, the match is final and undo is disabled.
//
// Exposed to QML as the `GameController` singleton.
class GameController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(GameState state READ getState NOTIFY gameChanged)

    // The game being played and its options (see startMatch()).
    Q_PROPERTY(GameType gameType READ getGameType NOTIFY gameChanged)
    Q_PROPERTY(QString gameName READ getGameName NOTIFY gameChanged)
    Q_PROPERTY(QVariantMap gameOptions READ getGameOptions NOTIFY gameChanged)

    // True between the match-winning checkout and confirmMatchResult().
    Q_PROPERTY(bool awaitingConfirmation READ isAwaitingConfirmation NOTIFY gameChanged)

    // One map per player, in throwing order: { storageId, name, score,
    // scoreText, detail, out, legsWon, setsWon, isCurrent }. `score` is the
    // game's number (remaining, points, lives...), `scoreText` how to show
    // it ("Bull", "3/7"...), `detail` a short note ("Not in yet"...).
    Q_PROPERTY(QVariantList players READ getPlayers NOTIFY gameChanged)
    Q_PROPERTY(int currentPlayerIndex READ getCurrentPlayerIndex NOTIFY gameChanged)
    Q_PROPERTY(int dartsThrownInTurn READ getDartsThrownInTurn NOTIFY gameChanged)

    // The current player threw 3 darts or busted; hits are ignored until
    // nextTurn() is called (button now, "darts pulled out" event later).
    Q_PROPERTY(bool turnComplete READ isTurnComplete NOTIFY gameChanged)
    Q_PROPERTY(bool turnBust READ isTurnBust NOTIFY gameChanged)

    // The current player's darts so far this turn: [{ sector, ring, points }]
    Q_PROPERTY(QVariantList currentTurnDarts READ getCurrentTurnDarts NOTIFY gameChanged)

    // Who won the most recent leg (valid in Leg/Set/MatchFinished), else -1.
    Q_PROPERTY(int lastLegWinnerIndex READ getLastLegWinnerIndex NOTIFY gameChanged)
    // The leg just finished was a draw (round games with a tied score).
    Q_PROPERTY(bool lastLegDrawn READ isLastLegDrawn NOTIFY gameChanged)

    // Round of the leg and how many there are (0 = no limit).
    Q_PROPERTY(int round READ getRound NOTIFY gameChanged)
    Q_PROPERTY(int roundLimit READ getRoundLimit NOTIFY gameChanged)
    // What the current player aims at ("17", "Any double", "D20"...).
    Q_PROPERTY(QString targetText READ getTargetText NOTIFY gameChanged)
    // A remark on the current turn ("BUST", "HALVED", "SHANGHAI!"...).
    Q_PROPERTY(QString turnNote READ getTurnNote NOTIFY gameChanged)

    // Cricket only: per player { marks: [7 x 0-3], points }, and which of
    // the 7 targets everyone has closed.
    Q_PROPERTY(QVariantList cricketMarks READ getCricketMarks NOTIFY gameChanged)
    Q_PROPERTY(QVariantList cricketDeadTargets READ getCricketDeadTargets NOTIFY gameChanged)

    Q_PROPERTY(int currentSet READ getCurrentSet NOTIFY gameChanged)
    Q_PROPERTY(int currentLeg READ getCurrentLeg NOTIFY gameChanged)

    Q_PROPERTY(int startingScore READ getStartingScore NOTIFY gameChanged)
    Q_PROPERTY(CheckoutRule checkoutRule READ getCheckoutRule NOTIFY gameChanged)
    Q_PROPERTY(CheckInRule checkInRule READ getCheckInRule NOTIFY gameChanged)
    Q_PROPERTY(int legsToWinSet READ getLegsToWinSet NOTIFY gameChanged)
    Q_PROPERTY(int setsToWinMatch READ getSetsToWinMatch NOTIFY gameChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY gameChanged)

    // Before the match: the bull-off (see startBullOff()). While it runs,
    // hits go to it, not to the game.
    Q_PROPERTY(bool bullOffActive READ isBullOffActive NOTIFY gameChanged)
    // In line-up order: [{ name, throwing, competing, thrown, sector, ring,
    // distance (mm, -1 unknown) }]
    Q_PROPERTY(QVariantList bullOffPlayers READ getBullOffPlayers NOTIFY gameChanged)
    // 1, then 2+ after ties.
    Q_PROPERTY(int bullOffRound READ getBullOffRound NOTIFY gameChanged)

public:
    // QML-visible mirrors of the core enums. The values are tied to the
    // core ones, so static_cast between them is safe.
    enum class GameState
    {
        NotStarted = static_cast<int>(core::GameState::NotStarted),
        InProgress = static_cast<int>(core::GameState::InProgress),
        LegFinished = static_cast<int>(core::GameState::LegFinished),
        SetFinished = static_cast<int>(core::GameState::SetFinished),
        MatchFinished = static_cast<int>(core::GameState::MatchFinished)
    };
    Q_ENUM(GameState)

    enum class CheckoutRule
    {
        StraightOut = static_cast<int>(core::CheckoutRule::StraightOut),
        DoubleOut = static_cast<int>(core::CheckoutRule::DoubleOut),
        MasterOut = static_cast<int>(core::CheckoutRule::MasterOut)
    };
    Q_ENUM(CheckoutRule)

    enum class GameType
    {
        X01 = static_cast<int>(core::GameType::X01),
        Cricket = static_cast<int>(core::GameType::Cricket),
        AroundTheClock = static_cast<int>(core::GameType::AroundTheClock),
        Shanghai = static_cast<int>(core::GameType::Shanghai),
        Elimination = static_cast<int>(core::GameType::Elimination),
        Highscore = static_cast<int>(core::GameType::Highscore),
        Killer = static_cast<int>(core::GameType::Killer),
        Splitscore = static_cast<int>(core::GameType::Splitscore),
        Bobs27 = static_cast<int>(core::GameType::Bobs27),
        Checkout121 = static_cast<int>(core::GameType::Checkout121)
    };
    Q_ENUM(GameType)

    enum class CheckInRule
    {
        StraightIn = static_cast<int>(core::CheckInRule::StraightIn),
        DoubleIn = static_cast<int>(core::CheckInRule::DoubleIn),
        MasterIn = static_cast<int>(core::CheckInRule::MasterIn)
    };
    Q_ENUM(CheckInRule)

    enum class CricketMode
    {
        Standard = static_cast<int>(core::CricketMode::Standard),
        CutThroat = static_cast<int>(core::CricketMode::CutThroat),
        NoScore = static_cast<int>(core::CricketMode::NoScore)
    };
    Q_ENUM(CricketMode)

    enum class AroundTheClockMode
    {
        Any = static_cast<int>(core::AroundTheClockMode::Any),
        Fast = static_cast<int>(core::AroundTheClockMode::Fast),
        Singles = static_cast<int>(core::AroundTheClockMode::Singles),
        Doubles = static_cast<int>(core::AroundTheClockMode::Doubles),
        Trebles = static_cast<int>(core::AroundTheClockMode::Trebles)
    };
    Q_ENUM(AroundTheClockMode)

    enum class Ring
    {
        Miss = static_cast<int>(core::Ring::Miss),
        Single = static_cast<int>(core::Ring::Single),
        Double = static_cast<int>(core::Ring::Double),
        Treble = static_cast<int>(core::Ring::Treble),
        OuterBull = static_cast<int>(core::Ring::OuterBull),
        InnerBull = static_cast<int>(core::Ring::InnerBull)
    };
    Q_ENUM(Ring)

    GameController(storage::Database *database, QObject *parent = nullptr);
    ~GameController() override;

    static void setInstance(GameController *instance);
    static GameController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    // A match configuration as QML sees it ({ legsToWinSet, startingScore,
    // checkInRule, ... }), and back. Missing keys take the defaults;
    // returns false for out-of-range values.
    static QVariantMap configToMap(const core::GameConfig &config);
    static bool configFromMap(int gameType, const QVariantMap &options, core::GameConfig &config);

    GameState getState() const;
    GameType getGameType() const;
    QString getGameName() const;
    QVariantMap getGameOptions() const;
    bool isAwaitingConfirmation() const;
    QVariantList getPlayers() const;
    int getCurrentPlayerIndex() const;
    int getDartsThrownInTurn() const;
    bool isTurnComplete() const;
    bool isTurnBust() const;
    QVariantList getCurrentTurnDarts() const;
    int getLastLegWinnerIndex() const;
    bool isLastLegDrawn() const;
    int getRound() const;
    int getRoundLimit() const;
    QString getTargetText() const;
    QString getTurnNote() const;
    QVariantList getCricketMarks() const;
    QVariantList getCricketDeadTargets() const;
    int getCurrentSet() const;
    int getCurrentLeg() const;
    int getStartingScore() const;
    CheckoutRule getCheckoutRule() const;
    CheckInRule getCheckInRule() const;
    int getLegsToWinSet() const;
    int getSetsToWinMatch() const;
    bool canUndo() const;
    bool isBullOffActive() const;
    // X01: the points the current turn scored so far (0 after a bust).
    int getTurnScore() const;
    QVariantList getBullOffPlayers() const;
    int getBullOffRound() const;

    // Starts a new match of `gameType` with stored players (storage ids,
    // in throwing order) and the game's options (see configToMap()). Any
    // match in progress is discarded without saving. Returns false (and
    // changes nothing) if the line-up is empty, too small for the game,
    // contains duplicates or unknown ids, or an option is out of range.
    Q_INVOKABLE bool startMatch(const QVariantList &playerIds, int gameType, const QVariantMap &options);

    // Replaces dart `index` of the current turn (0-2) with another field,
    // keeping the darts after it -- for a dart the board got wrong. Returns
    // false if there is no such dart or the field is impossible.
    Q_INVOKABLE bool correctDart(int index, int sector, int ring);

    // Like startMatch(), but first everybody throws one dart at the bull,
    // in line-up order; the closest starts, the others follow by how close
    // they came (see BullOff). The match itself starts once that is decided.
    Q_INVOKABLE bool startBullOff(const QVariantList &playerIds, int gameType, const QVariantMap &options);

    // Ends the bull-off: this player (line-up index) starts.
    Q_INVOKABLE void decideBullOff(int playerIndex);

    // An X01 match (straight in).
    Q_INVOKABLE bool startGame(const QVariantList &playerIds, int startingScore, int checkoutRule,
                               int legsToWinSet, int setsToWinMatch);

    // The same game, options and players again.
    Q_INVOKABLE bool rematch();

    // Reverts the last throw, including a leg/set/match win it caused.
    // Not possible across a leg boundary, or once the match is confirmed.
    Q_INVOKABLE void undoLastThrow();


    // Continues after a won leg or set. Only valid in Leg/SetFinished.
    Q_INVOKABLE void startNextLeg();

    // Confirms the final result and saves the match. Only valid while
    // awaitingConfirmation. Returns false (and stays unconfirmed, so the
    // user can retry) if saving failed.
    Q_INVOKABLE bool confirmMatchResult();

    // Drops the current match without saving it.
    Q_INVOKABLE void abandonGame();

public slots:
    // A raw hit, from the board or manual entry. `ring` is a Ring value.
    // Ignored unless a match is in progress; impossible combinations
    // (per ScoringEngine) emit invalidHit() instead.
    // distanceMm: from the board's centre if known (board taps, detection),
    // used by the bull-off only. Entered by hand -- see recordBoardHit().
    void recordHit(int sector, int ring, double distanceMm = -1.0);
    // The same for a hit the connected board reported (counts for the
    // board's accuracy).
    void recordBoardHit(int sector, int ring, double distanceMm = -1.0);
    // Whether a real board (not the simulator) is connected: hand-entered
    // darts then count as corrections of the board.
    void setBoardConnected(bool connected);

    // Passes the turn to the next player. Normally called once the turn is
    // complete; called earlier, the darts not thrown/detected yet are
    // recorded as misses first (e.g. a bounce-out the board never saw),
    // so every turn in the log has three darts. A slot, so a future board
    // event (darts pulled out) can be connected to it directly.
    void nextTurn();

    // The board reports the darts were pulled out: ends the turn like
    // nextTurn(), but only if at least one dart of this turn was detected.
    // A takeout with nothing thrown yet (e.g. the previous player's darts
    // pulled late) must not end the new player's turn with three misses.
    void handleBoardTakeout();
    // The board says it isn't sure about the dart it just reported: marked
    // on that dart until it is corrected or the turn ends.
    void markLastBoardDartUncertain();

signals:
    // Any of the properties above may have changed.
    void gameChanged();

    void gameStarted(const QVariantList &playerIds);
    void throwRecorded(int playerIndex, int sector, int ring, int points);
    // The same, but only for darts actually thrown: not for the misses
    // that fill a turn up on "Next" (for the caller and sounds).
    void dartThrown(int playerIndex, int sector, int ring, int points);
    // The turn passed on and this player throws next.
    void turnPassed(int playerIndex);
    void throwUndone();
    void invalidHit(int sector, int ring);
    // A valid hit arrived while the turn was already complete.
    void hitIgnoredTurnComplete();
    void bust(int playerIndex);
    void legWon(int playerIndex);
    // A leg ended in a draw (nobody gets it).
    void legDrawn();
    void setWon(int playerIndex);
    // The match is won but not yet saved -- show the confirmation screen.
    void matchWon(int playerIndex);
    void matchSaved(int gameId);
    void matchSaveFailed();
    // The bull-off is over: playerName starts the match.
    void bullOffDecided(const QString &playerName);
    // The players named throw at the bull again.
    void bullOffTied(const QStringList &playerNames);
    // Dart `index` of the current turn was corrected.
    void dartCorrected(int index);

private:
    void recordDart(const core::Dart &dart, storage::DartSource source);
    void handleHit(int sector, int ring, double distanceMm, bool fromBoard);
    bool beginMatch(const QVariantList &playerIds, int gameType, const QVariantMap &options, bool announce);
    void finishBullOff();

    storage::Database *mDatabase;
    std::unique_ptr<core::Game> mGame; // never null
    core::ScoringEngine mScoringEngine;

    std::vector<int> mStoragePlayerIds; // parallel to mGame->getPlayers()
    std::vector<storage::RecordedThrow> mMatchThrows;
    bool mMatchConfirmed;
    bool mBoardConnected;
    bool mFillingTurn; // nextTurn() adds misses

    core::BullOff mBullOff;
    bool mBullOffActive;
    // The line-up and settings the bull-off is for; also what a rematch
    // bulls off again (empty: the match had no bull-off).
    QVariantList mBullOffLineUp;
    int mBullOffGameType;
    QVariantMap mBullOffOptions;

    static GameController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H

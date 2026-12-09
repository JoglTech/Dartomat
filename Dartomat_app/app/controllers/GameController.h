#ifndef DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H

#include <QObject>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>
#include <vector>

#include "core/game/Dart.h"
#include "core/game/GameEngine.h"
#include "core/game/GameState.h"
#include "core/scoring/ScoringEngine.h"
#include "storage/Database.h"

class QQmlEngine;
class QJSEngine;

namespace dartomat::app {

// Bridges QML to core::GameEngine and is the single entry point for hits,
// whether they come from the board (main.cpp connects
// DeviceController::hitReceived to recordHit()) or are entered by hand.
//
// Responsibilities beyond wrapping GameEngine:
//  - validates raw hits via core::ScoringEngine before they reach the
//    engine (the one-way pipeline from Phases 2-4);
//  - keeps the full match's throw log, since GameEngine only remembers the
//    current leg, and flags each throw as checkout attempt/success for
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

    // True between the match-winning checkout and confirmMatchResult().
    Q_PROPERTY(bool awaitingConfirmation READ isAwaitingConfirmation NOTIFY gameChanged)

    // One map per player, in throwing order:
    // { storageId, name, score, legsWon, setsWon, isCurrent }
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

    Q_PROPERTY(int currentSet READ getCurrentSet NOTIFY gameChanged)
    Q_PROPERTY(int currentLeg READ getCurrentLeg NOTIFY gameChanged)

    Q_PROPERTY(int startingScore READ getStartingScore NOTIFY gameChanged)
    Q_PROPERTY(CheckoutRule checkoutRule READ getCheckoutRule NOTIFY gameChanged)
    Q_PROPERTY(int legsToWinSet READ getLegsToWinSet NOTIFY gameChanged)
    Q_PROPERTY(int setsToWinMatch READ getSetsToWinMatch NOTIFY gameChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY gameChanged)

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

    GameState getState() const;
    bool isAwaitingConfirmation() const;
    QVariantList getPlayers() const;
    int getCurrentPlayerIndex() const;
    int getDartsThrownInTurn() const;
    bool isTurnComplete() const;
    bool isTurnBust() const;
    QVariantList getCurrentTurnDarts() const;
    int getLastLegWinnerIndex() const;
    int getCurrentSet() const;
    int getCurrentLeg() const;
    int getStartingScore() const;
    CheckoutRule getCheckoutRule() const;
    int getLegsToWinSet() const;
    int getSetsToWinMatch() const;
    bool canUndo() const;

    // Starts a new match with stored players (storage ids, in throwing
    // order). Any match in progress is discarded without saving. Returns
    // false (and changes nothing) if the line-up is empty, contains
    // duplicates or unknown ids, or the config is out of range.
    Q_INVOKABLE bool startGame(const QVariantList &playerIds, int startingScore, int checkoutRule,
                               int legsToWinSet, int setsToWinMatch);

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
    void recordHit(int sector, int ring);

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

signals:
    // Any of the properties above may have changed.
    void gameChanged();

    void gameStarted(const QVariantList &playerIds);
    void throwRecorded(int playerIndex, int sector, int ring, int points);
    void throwUndone();
    void invalidHit(int sector, int ring);
    // A valid hit arrived while the turn was already complete.
    void hitIgnoredTurnComplete();
    void bust(int playerIndex);
    void legWon(int playerIndex);
    void setWon(int playerIndex);
    // The match is won but not yet saved -- show the confirmation screen.
    void matchWon(int playerIndex);
    void matchSaved(int gameId);
    void matchSaveFailed();

private:
    void recordDart(const core::Dart &dart);

    storage::Database *mDatabase;
    core::GameEngine mEngine;
    core::ScoringEngine mScoringEngine;

    std::vector<int> mStoragePlayerIds; // parallel to mEngine.getPlayers()
    std::vector<storage::RecordedThrow> mMatchThrows;
    int mLastLegWinnerIndex;
    bool mMatchConfirmed;

    static GameController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_GAMECONTROLLER_H

#ifndef DARTOMAT_APP_CONTROLLERS_STATISTICSCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_STATISTICSCONTROLLER_H

#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class QJSEngine;

namespace dartomat::storage {
class Database;
}

namespace dartomat::app {

// Read-only QML access to stored game history and per-player statistics.
// Converts storage's plain std:: types to QVariant maps/lists at this
// boundary, as decided in Phase 5.
//
// The Database is owned by main.cpp and shared with GameController and
// PlayerController. dataChanged() fires whenever something new was
// written (main.cpp connects GameController::matchSaved and
// PlayerController::playersChanged to notifyDataChanged()), so QML can
// re-query.
//
// Exposed to QML as the `StatisticsController` singleton.
class StatisticsController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // Completed games, newest first, each a map:
    // { id, playedAt, startingScore, checkoutRule, legsToWinSet,
    //   setsToWinMatch, winnerPlayerId, players: [{ id, name, setsWon }] }
    Q_PROPERTY(QVariantList gameHistory READ getGameHistory NOTIFY dataChanged)

public:
    StatisticsController(storage::Database *database, QObject *parent = nullptr);
    ~StatisticsController() override;

    static void setInstance(StatisticsController *instance);
    static StatisticsController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    QVariantList getGameHistory() const;

    // { totalThrows, totalPoints, threeDartAverage, checkoutAttempts,
    //   successfulCheckouts, checkoutPercentage }
    Q_INVOKABLE QVariantMap playerStatistics(int playerId) const;

    // The player's figures per game type they played, in game-type order:
    // [{ gameType, gamesPlayed, gamesWon, dartsThrown,
    //    values: [{ label, value (text, "–" if none yet) }],
    //    trendLabel, trendPercent, trend: [the first figure of each of the
    //    last 30 games, oldest first],
    //    hits: [22 counts: the numbers 1-20, the bull, misses] }]
    Q_INVOKABLE QVariantList gameTypeStatistics(int playerId) const;

    // How well the board recognizes darts, over all saved games:
    // { detected, corrected, total, percent (-1 without any) } -- a dart
    // counts as corrected if it was changed or entered by hand while a board
    // was connected.
    Q_INVOKABLE QVariantMap boardAccuracy() const;

    // Same shape as one gameHistory entry, plus
    // throws: [{ playerId, setNumber, legNumber, sector, ring, points,
    //            isCheckoutAttempt, isSuccessfulCheckout }].
    // Empty map if the game doesn't exist.
    Q_INVOKABLE QVariantMap gameDetails(int gameId) const;

public slots:
    void notifyDataChanged();

signals:
    void dataChanged();

private:
    storage::Database *mDatabase;

    static StatisticsController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_STATISTICSCONTROLLER_H

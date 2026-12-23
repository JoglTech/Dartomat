#ifndef DARTOMAT_APP_CONTROLLERS_TOURNAMENTCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_TOURNAMENTCONTROLLER_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QVariantMap>
#include <QtQmlIntegration/qqmlintegration.h>

#include "core/tournament/Tournament.h"
#include "storage/Database.h"

class QQmlEngine;
class QJSEngine;

namespace dartomat::app {

class GameController;

// Local tournaments: creates and stores them, shows their schedule, tables
// and bracket, and plays their matches as normal games through the
// GameController. A match's result is taken over when the GameController
// saves the game (matchSaved), so tournament games also count in the
// statistics like any other game.
//
// Exposed to QML as the `TournamentController` singleton.
class TournamentController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // All tournaments, newest first: [{ id, name, format, formatName,
    // gameType, gameName, playerCount, played, total, finished, winnerName,
    // createdAt }]
    Q_PROPERTY(QVariantList tournaments READ getTournaments NOTIFY tournamentsChanged)
    // Players by tournaments won: [{ name, titles }], most first.
    Q_PROPERTY(QVariantList hallOfFame READ getHallOfFame NOTIFY tournamentsChanged)

    // The tournament opened with openTournament(), empty if none. See
    // describeCurrent() for its keys.
    Q_PROPERTY(QVariantMap current READ getCurrent NOTIFY currentChanged)

    // A tournament match is being played (or was just finished) in the
    // GameController; the game page then leads back to the tournament.
    Q_PROPERTY(bool playingMatch READ isPlayingMatch NOTIFY activeMatchChanged)
    // E.g. "Christmas Cup · Semi-final".
    Q_PROPERTY(QString activeMatchTitle READ getActiveMatchTitle NOTIFY activeMatchChanged)

public:
    enum class Format
    {
        Knockout = static_cast<int>(core::TournamentFormat::Knockout),
        League = static_cast<int>(core::TournamentFormat::League),
        GroupsKnockout = static_cast<int>(core::TournamentFormat::GroupsKnockout)
    };
    Q_ENUM(Format)

    TournamentController(storage::Database *database, GameController *gameController, QObject *parent = nullptr);
    ~TournamentController() override;

    static void setInstance(TournamentController *instance);
    static TournamentController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    QVariantList getTournaments() const;
    QVariantList getHallOfFame() const;
    QVariantMap getCurrent() const;
    bool isPlayingMatch() const;
    QString getActiveMatchTitle() const;

    // Why these settings won't do, as a sentence for the user; empty if
    // they are fine.
    Q_INVOKABLE QString checkSetup(int format, int playerCount, int groupCount, int advancePerGroup) const;
    // Smallest field for the format.
    Q_INVOKABLE int minPlayers(int format) const;

    // Creates and opens a tournament. playerIds in seed order (the first
    // is the top seed) unless `shuffle`. Returns its id, or -1 if the
    // settings, the game or the players don't fit.
    Q_INVOKABLE int createTournament(const QString &name, int format, const QVariantList &playerIds, int gameType,
                                     const QVariantMap &gameOptions, int groupCount, int advancePerGroup,
                                     bool shuffle);
    Q_INVOKABLE bool openTournament(int tournamentId);
    Q_INVOKABLE void closeTournament();
    Q_INVOKABLE bool removeTournament(int tournamentId);

    // Starts match `matchNumber` of the open tournament in the
    // GameController (with a bull-off first if `bullOff`). False if it
    // can't be played now.
    Q_INVOKABLE bool playMatch(int matchNumber, bool bullOff);

    // Display name of a format.
    Q_INVOKABLE QString formatName(int format) const;

signals:
    void tournamentsChanged();
    void currentChanged();
    void activeMatchChanged();
    // A match result was taken over.
    void matchRecorded(const QString &winnerName);
    // The open tournament has its winner.
    void tournamentWon(const QString &tournamentName, const QString &winnerName);

private:
    void onGameStarted();
    void onMatchSaved(int gameId);
    bool load(int tournamentId);
    QString playerName(int seed) const;
    QString roundName(int round) const;
    QString stageName(const core::TournamentMatch &match) const;
    QVariantMap describeMatch(const core::TournamentMatch &match) const;
    QVariantMap describeCurrent() const;
    QVariantMap describe(const storage::StoredTournament &stored, const core::Tournament &tournament) const;
    static core::TournamentSettings settingsOf(const storage::StoredTournament &stored);
    static bool rebuild(const storage::StoredTournament &stored, core::Tournament &tournament);

    storage::Database *mDatabase;
    GameController *mGameController;

    // The open tournament.
    bool mLoaded = false;
    storage::StoredTournament mStored;
    core::Tournament mTournament;

    // The tournament match running in the GameController.
    int mActiveTournamentId = -1;
    int mActiveMatch = -1;
    bool mStartingMatch = false;

    static TournamentController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_TOURNAMENTCONTROLLER_H

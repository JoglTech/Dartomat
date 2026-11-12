#ifndef DARTOMAT_APP_CONTROLLERS_PLAYERCONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_PLAYERCONTROLLER_H

#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

class QQmlEngine;
class QJSEngine;

namespace dartomat::storage {
class Database;
}

namespace dartomat::app {

// QML access to the stored player roster (storage::StoredPlayer): list,
// add, rename, remove. Backs the players page, where the line-up for a
// new game is picked; the selected ids are then passed to
// GameController::startGame().
//
// Exposed to QML as the `PlayerController` singleton.
class PlayerController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    // All stored players, each a map { id, name }, sorted by name.
    Q_PROPERTY(QVariantList players READ getPlayers NOTIFY playersChanged)

public:
    PlayerController(storage::Database *database, QObject *parent = nullptr);
    ~PlayerController() override;

    static void setInstance(PlayerController *instance);
    static PlayerController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    QVariantList getPlayers() const;

    // Names are trimmed; empty names and names already taken (ignoring
    // case) are rejected. addPlayer returns the new id, or -1.
    Q_INVOKABLE int addPlayer(const QString &name);
    Q_INVOKABLE bool renamePlayer(int playerId, const QString &newName);
    Q_INVOKABLE bool removePlayer(int playerId);

    // Name of a stored player, or an empty string if unknown.
    Q_INVOKABLE QString playerName(int playerId) const;

signals:
    void playersChanged();

private:
    bool isNameTaken(const QString &name, int ignoredPlayerId) const;

    storage::Database *mDatabase;

    static PlayerController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_PLAYERCONTROLLER_H

#include "app/controllers/PlayerController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QVariantMap>
#include <algorithm>

#include "storage/Database.h"

namespace dartomat::app {

PlayerController *PlayerController::sInstance = nullptr;

PlayerController::PlayerController(storage::Database *database, QObject *parent)
    : QObject(parent)
    , mDatabase(database)
{
}

PlayerController::~PlayerController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void PlayerController::setInstance(PlayerController *instance)
{
    sInstance = instance;
}

PlayerController *PlayerController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT_X(sInstance, "PlayerController::create", "setInstance() must be called before QML loads");
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

QVariantList PlayerController::getPlayers() const
{
    QVariantList players;
    if (!mDatabase) {
        return players;
    }

    auto stored = mDatabase->getAllPlayers();
    std::sort(stored.begin(), stored.end(), [](const auto &a, const auto &b) {
        return QString::fromStdString(a.name).compare(QString::fromStdString(b.name), Qt::CaseInsensitive) < 0;
    });

    for (const auto &player : stored) {
        players.append(QVariantMap {
            { QStringLiteral("id"), player.id },
            { QStringLiteral("name"), QString::fromStdString(player.name) },
        });
    }
    return players;
}

int PlayerController::addPlayer(const QString &name)
{
    const QString trimmed = name.trimmed();
    if (!mDatabase || trimmed.isEmpty() || isNameTaken(trimmed, -1)) {
        return -1;
    }

    const int id = mDatabase->addPlayer(trimmed.toStdString());
    if (id >= 0) {
        emit playersChanged();
    }
    return id;
}

bool PlayerController::renamePlayer(int playerId, const QString &newName)
{
    const QString trimmed = newName.trimmed();
    if (!mDatabase || trimmed.isEmpty() || isNameTaken(trimmed, playerId)) {
        return false;
    }

    const bool ok = mDatabase->renamePlayer(playerId, trimmed.toStdString());
    if (ok) {
        emit playersChanged();
    }
    return ok;
}

bool PlayerController::removePlayer(int playerId)
{
    if (!mDatabase) {
        return false;
    }

    const bool ok = mDatabase->removePlayer(playerId);
    if (ok) {
        emit playersChanged();
    }
    return ok;
}

QString PlayerController::playerName(int playerId) const
{
    if (!mDatabase) {
        return {};
    }
    const auto player = mDatabase->getPlayer(playerId);
    return player ? QString::fromStdString(player->name) : QString();
}

bool PlayerController::isNameTaken(const QString &name, int ignoredPlayerId) const
{
    for (const auto &player : mDatabase->getAllPlayers()) {
        if (player.id != ignoredPlayerId
            && QString::fromStdString(player.name).compare(name, Qt::CaseInsensitive) == 0) {
            return true;
        }
    }
    return false;
}

} // namespace dartomat::app

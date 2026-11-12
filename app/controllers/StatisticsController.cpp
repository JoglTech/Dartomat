#include "app/controllers/StatisticsController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QString>

#include "core/game/Dart.h"
#include "storage/Database.h"

namespace dartomat::app {

namespace {

void putConfig(QVariantMap &map, const core::GameConfig &config)
{
    map.insert(QStringLiteral("startingScore"), config.startingScore);
    map.insert(QStringLiteral("checkoutRule"), static_cast<int>(config.checkoutRule));
    map.insert(QStringLiteral("legsToWinSet"), config.legsToWinSet);
    map.insert(QStringLiteral("setsToWinMatch"), config.setsToWinMatch);
}

} // namespace

StatisticsController *StatisticsController::sInstance = nullptr;

StatisticsController::StatisticsController(storage::Database *database, QObject *parent)
    : QObject(parent)
    , mDatabase(database)
{
}

StatisticsController::~StatisticsController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void StatisticsController::setInstance(StatisticsController *instance)
{
    sInstance = instance;
}

StatisticsController *StatisticsController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT_X(sInstance, "StatisticsController::create", "setInstance() must be called before QML loads");
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

QVariantList StatisticsController::getGameHistory() const
{
    QVariantList history;
    if (!mDatabase) {
        return history;
    }

    for (const auto &summary : mDatabase->getGameHistory()) {
        QVariantMap game;
        game.insert(QStringLiteral("id"), summary.id);
        game.insert(QStringLiteral("playedAt"), QString::fromStdString(summary.playedAt));
        putConfig(game, summary.config);
        game.insert(QStringLiteral("winnerPlayerId"), summary.winnerPlayerId);

        QVariantList players;
        for (std::size_t i = 0; i < summary.players.size(); ++i) {
            players.append(QVariantMap {
                { QStringLiteral("id"), summary.players[i].id },
                { QStringLiteral("name"), QString::fromStdString(summary.players[i].name) },
                { QStringLiteral("setsWon"), i < summary.setsWonByPlayer.size() ? summary.setsWonByPlayer[i] : 0 },
            });
        }
        game.insert(QStringLiteral("players"), players);
        history.append(game);
    }
    return history;
}

QVariantMap StatisticsController::playerStatistics(int playerId) const
{
    const storage::PlayerStatistics stats = mDatabase ? mDatabase->getPlayerStatistics(playerId) : storage::PlayerStatistics {};
    return QVariantMap {
        { QStringLiteral("totalThrows"), stats.totalThrows },
        { QStringLiteral("totalPoints"), stats.totalPoints },
        { QStringLiteral("threeDartAverage"), stats.threeDartAverage },
        { QStringLiteral("checkoutAttempts"), stats.checkoutAttempts },
        { QStringLiteral("successfulCheckouts"), stats.successfulCheckouts },
        { QStringLiteral("checkoutPercentage"), stats.checkoutPercentage },
    };
}

QVariantMap StatisticsController::gameDetails(int gameId) const
{
    if (!mDatabase) {
        return {};
    }
    const auto result = mDatabase->getGameDetails(gameId);
    if (!result) {
        return {};
    }

    QVariantMap game;
    game.insert(QStringLiteral("id"), result->id);
    game.insert(QStringLiteral("playedAt"), QString::fromStdString(result->playedAt));
    putConfig(game, result->config);
    game.insert(QStringLiteral("winnerPlayerId"), result->winnerPlayerId);

    QVariantList players;
    for (std::size_t i = 0; i < result->playerIds.size(); ++i) {
        const int id = result->playerIds[i];
        const auto stored = mDatabase->getPlayer(id);
        players.append(QVariantMap {
            { QStringLiteral("id"), id },
            { QStringLiteral("name"), stored ? QString::fromStdString(stored->name) : QString() },
            { QStringLiteral("setsWon"), i < result->setsWonByPlayer.size() ? result->setsWonByPlayer[i] : 0 },
        });
    }
    game.insert(QStringLiteral("players"), players);

    QVariantList throws;
    throws.reserve(static_cast<qsizetype>(result->throws.size()));
    for (const auto &recorded : result->throws) {
        throws.append(QVariantMap {
            { QStringLiteral("playerId"), recorded.playerId },
            { QStringLiteral("setNumber"), recorded.setNumber },
            { QStringLiteral("legNumber"), recorded.legNumber },
            { QStringLiteral("sector"), recorded.sector },
            { QStringLiteral("ring"), static_cast<int>(recorded.ring) },
            { QStringLiteral("points"), core::Dart(recorded.sector, recorded.ring).getPoints() },
            { QStringLiteral("isCheckoutAttempt"), recorded.isCheckoutAttempt },
            { QStringLiteral("isSuccessfulCheckout"), recorded.isSuccessfulCheckout },
        });
    }
    game.insert(QStringLiteral("throws"), throws);
    return game;
}

void StatisticsController::notifyDataChanged()
{
    emit dataChanged();
}

} // namespace dartomat::app

#include "app/controllers/StatisticsController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QString>

#include "app/controllers/GameController.h"
#include "core/game/Dart.h"
#include "core/game/Games.h"
#include "storage/Database.h"
#include "storage/GameStatistics.h"

namespace dartomat::app {

namespace {

// The game type and all its options, under the keys GameController uses.
void putConfig(QVariantMap &map, const core::GameConfig &config)
{
    map.insert(GameController::configToMap(config));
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
        { QStringLiteral("gamesPlayed"), stats.gamesPlayed },
        { QStringLiteral("gamesWon"), stats.gamesWon },
        { QStringLiteral("totalThrows"), stats.totalThrows },
        { QStringLiteral("totalPoints"), stats.totalPoints },
        { QStringLiteral("threeDartAverage"), stats.threeDartAverage },
        { QStringLiteral("checkoutAttempts"), stats.checkoutAttempts },
        { QStringLiteral("successfulCheckouts"), stats.successfulCheckouts },
        { QStringLiteral("checkoutPercentage"), stats.checkoutPercentage },
    };
}

QVariantMap StatisticsController::boardAccuracy() const
{
    const storage::Database::BoardAccuracy accuracy
        = mDatabase ? mDatabase->getBoardAccuracy() : storage::Database::BoardAccuracy {};
    const int total = accuracy.detected + accuracy.corrected;
    return QVariantMap {
        { QStringLiteral("detected"), accuracy.detected },
        { QStringLiteral("corrected"), accuracy.corrected },
        { QStringLiteral("total"), total },
        { QStringLiteral("percent"), total > 0 ? 100.0 * accuracy.detected / total : -1.0 },
    };
}

QVariantList StatisticsController::gameTypeStatistics(int playerId) const
{
    if (!mDatabase) {
        return {};
    }
    const std::vector<storage::GameResult> games = mDatabase->getPlayerGames(playerId);

    QVariantList result;
    for (int typeValue = 0; core::isValidGameType(typeValue); ++typeValue) {
        const auto type = static_cast<core::GameType>(typeValue);
        const storage::GameTypeStatistics stats = storage::computeGameTypeStatistics(type, playerId, games);
        if (stats.gamesPlayed == 0) {
            continue;
        }

        QVariantList values;
        for (const storage::StatValue &value : stats.values) {
            QString text = QStringLiteral("\u2013");
            if (value.available) {
                switch (value.format) {
                case storage::StatValue::Format::Count:
                    text = QString::number(static_cast<long long>(value.value));
                    break;
                case storage::StatValue::Format::Decimal:
                    text = QString::number(value.value, 'f', 1);
                    break;
                case storage::StatValue::Format::Percent:
                    text = QString::number(value.value, 'f', 1) + QLatin1Char('%');
                    break;
                case storage::StatValue::Format::Double:
                    text = value.value >= 25 ? QStringLiteral("Bull")
                                             : QStringLiteral("D%1").arg(static_cast<int>(value.value));
                    break;
                }
            }
            values.append(QVariantMap {
                { QStringLiteral("label"), QString::fromStdString(value.label) },
                { QStringLiteral("value"), text },
            });
        }
        // The last games' first figure, for a small chart.
        constexpr std::size_t kTrendGames = 30;
        const storage::Trend trend = storage::computeTrend(type, playerId, games);
        QVariantList trendValues;
        const std::size_t first = trend.points.size() > kTrendGames ? trend.points.size() - kTrendGames : 0;
        for (std::size_t i = first; i < trend.points.size(); ++i) {
            trendValues.append(trend.points[i].value);
        }
        QVariantList hits;
        for (const int count : storage::countHitsByNumber(type, playerId, games)) {
            hits.append(count);
        }

        result.append(QVariantMap {
            { QStringLiteral("gameType"), typeValue },
            { QStringLiteral("gamesPlayed"), stats.gamesPlayed },
            { QStringLiteral("gamesWon"), stats.gamesWon },
            { QStringLiteral("dartsThrown"), stats.dartsThrown },
            { QStringLiteral("values"), values },
            { QStringLiteral("trendLabel"), QString::fromStdString(trend.label) },
            { QStringLiteral("trendPercent"), trend.format == storage::StatValue::Format::Percent },
            { QStringLiteral("trend"), trendValues },
            { QStringLiteral("hits"), hits },
        });
    }
    return result;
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

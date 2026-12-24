#include <QDebug>
#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QStandardPaths>

#include "app/controllers/DeviceController.h"
#include "app/controllers/GameController.h"
#include "app/controllers/PlayerController.h"
#include "app/controllers/SettingsController.h"
#include "app/controllers/StatisticsController.h"
#include "app/controllers/TournamentController.h"
#include "storage/Database.h"

using namespace dartomat;

namespace {

// The detection's error code for "the dart just reported may be in the
// neighbouring field" (DetectorError::DartUncertain).
constexpr int kDartUncertainError = 7;

} // namespace

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    app.setApplicationName("Dartomat");
    app.setOrganizationName("Dartomat");
    app.setApplicationDisplayName("Dartomat");
    app.setApplicationVersion(DARTOMAT_VERSION);
    // Window/taskbar icon on Windows and Linux; macOS takes the bundle's .icns.
    app.setWindowIcon(QIcon(":/icons/dartomat-256.png"));
    // Linux: ties the windows to app/linux/org.dartomat.app.desktop, so the
    // desktop shows that entry's name and icon for them.
    app.setDesktopFileName("org.dartomat.app");

    // Basic is the one Qt Quick Controls style that fully follows the
    // app's own palette (Main.qml), so light/dark theming works the same
    // on every platform.
    QQuickStyle::setStyle("Basic");

    // Database lives in the platform's per-user app data folder
    // (macOS: ~/Library/Application Support/Dartomat/Dartomat).
    const QString dataDir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dataDir);
    storage::Database database;
    if (!database.open(QDir(dataDir).filePath("dartomat.sqlite").toStdString())) {
        // Keep running: playing still works, only players/history/stats
        // are unavailable. Controllers handle a closed database gracefully.
        qWarning() << "Could not open the database in" << dataDir;
    }

    // Controllers are owned here (stack, outliving the QML engine below)
    // and handed to QML as singletons via their static create().
    app::SettingsController settingsController(nullptr);
    app::PlayerController playerController(&database);
    app::StatisticsController statisticsController(&database);
    app::GameController gameController(&database);
    app::DeviceController deviceController(&settingsController);
    app::TournamentController tournamentController(&database, &gameController);

    app::SettingsController::setInstance(&settingsController);
    app::PlayerController::setInstance(&playerController);
    app::StatisticsController::setInstance(&statisticsController);
    app::GameController::setInstance(&gameController);
    app::DeviceController::setInstance(&deviceController);
    app::TournamentController::setInstance(&tournamentController);

    // Board hits go straight into the game -- no QML involvement.
    QObject::connect(&deviceController, &app::DeviceController::hitReceived,
                     &gameController, &app::GameController::recordBoardHit);
    // Hand-entered darts count against the board's accuracy only while a
    // real board is connected.
    const auto updateBoardConnected = [&deviceController, &gameController] {
        gameController.setBoardConnected(deviceController.getConnectionState()
                                             == app::DeviceController::ConnectionState::Connected
                                         && !deviceController.isSimulatorConnected());
    };
    QObject::connect(&deviceController, &app::DeviceController::connectionStateChanged, &gameController,
                     updateBoardConnected);
    updateBoardConnected();
    QObject::connect(&deviceController, &app::DeviceController::takeoutReceived,
                     &gameController, &app::GameController::handleBoardTakeout);
    // ERROR 7: the dart just reported may be in the neighbouring field.
    QObject::connect(&deviceController, &app::DeviceController::deviceErrorReceived, &gameController,
                     [&gameController](int code, const QString &) {
                         if (code == kDartUncertainError) {
                             gameController.markLastBoardDartUncertain();
                         }
                     });

    QObject::connect(&gameController, &app::GameController::gameStarted,
                     &settingsController, &app::SettingsController::setLastPlayerIds);
    QObject::connect(&gameController, &app::GameController::matchSaved,
                     &statisticsController, &app::StatisticsController::notifyDataChanged);
    QObject::connect(&playerController, &app::PlayerController::playersChanged,
                     &statisticsController, &app::StatisticsController::notifyDataChanged);
    // Tournaments show player names: a rename shows there too.
    QObject::connect(&playerController, &app::PlayerController::playersChanged,
                     &tournamentController, &app::TournamentController::tournamentsChanged);
    QObject::connect(&playerController, &app::PlayerController::playersChanged,
                     &tournamentController, &app::TournamentController::currentChanged);

    QQmlApplicationEngine engine;
    engine.loadFromModule("Dartomat", "Main");

    if (engine.rootObjects().isEmpty()) {
        return -1;
    }

    deviceController.startAutoConnect();

    return app.exec();
}

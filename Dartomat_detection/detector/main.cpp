// dartomat-detector -- the detection as a program for the Raspberry Pi.
//
//   dartomat-detector --init-config   find the cameras, write a configuration
//   dartomat-detector --check         check configuration and cameras, then exit
//   dartomat-detector                 run until Ctrl+C / SIGTERM
//
// So far it checks its cameras and logs the messages the app would get;
// capture, detection and the Bluetooth link follow (see PROJECT_PLAN.md).

#include <csignal>
#include <iostream>

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTimer>

#include "config/ConfigFile.h"
#include "logging/Logger.h"
#include "protocol/DartomatProtocol.h"
#include "vision/CameraDiscovery.h"
#include "vision/DartDetector.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

constexpr int kExitOk = 0;
constexpr int kExitCameraProblem = 1;
constexpr int kExitConfigProblem = 2;

constexpr int kStopCheckIntervalMs = 200;

volatile std::sig_atomic_t gStopRequested = 0;

void requestStop(int)
{
    gStopRequested = 1;
}

QString defaultConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/dartomat/detector.json");
}

QString defaultLogPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/dartomat/detector.log");
}

int initConfig(const QString &path)
{
    if (QFile::exists(path)) {
        std::cerr << path.toStdString() << " already exists. Delete it first to start over.\n";
        return kExitConfigProblem;
    }

    DetectorConfig config;
    for (const DiscoveredCamera &camera : discoverCameras()) {
        const std::string name = "cam" + std::to_string(config.cameras.size() + 1);
        config.cameras.push_back({ name, camera.path, true });
        std::cout << name << ": " << camera.device << " at " << camera.path << "\n";
    }
    const auto problems = validate(config);
    if (!problems.empty()) {
        for (const std::string &problem : problems) {
            std::cerr << "Error: " << problem << "\n";
        }
        return kExitCameraProblem;
    }

    std::string error;
    if (!saveConfig(config, path, &error)) {
        std::cerr << "Cannot write " << path.toStdString() << ": " << error << "\n";
        return kExitConfigProblem;
    }
    std::cout << "Configuration written to " << path.toStdString() << "\n";
    return kExitOk;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Dartomat dart detection"));
    parser.addHelpOption();
    const QCommandLineOption configOption({ QStringLiteral("c"), QStringLiteral("config") },
                                          QStringLiteral("Configuration file (default: %1).").arg(defaultConfigPath()),
                                          QStringLiteral("file"), defaultConfigPath());
    const QCommandLineOption initOption(QStringLiteral("init-config"),
                                        QStringLiteral("Find the connected cameras and write a new configuration."));
    const QCommandLineOption checkOption(QStringLiteral("check"),
                                         QStringLiteral("Check configuration and cameras, then exit."));
    parser.addOptions({ configOption, initOption, checkOption });
    parser.process(app);

    const QString configPath = parser.value(configOption);
    if (parser.isSet(initOption)) {
        return initConfig(configPath);
    }

    Logger logger;
    const ConfigLoadResult loaded = loadConfig(configPath);
    for (const std::string &warning : loaded.warnings) {
        logger.warning("Configuration: " + warning);
    }
    if (!loaded.config) {
        logger.error("Cannot use the configuration " + configPath.toStdString());
        for (const std::string &error : loaded.errors) {
            logger.error("  " + error);
        }
        if (!QFile::exists(configPath)) {
            logger.error("Create one with: dartomat-detector --init-config");
        }
        return kExitConfigProblem;
    }
    const DetectorConfig &config = *loaded.config;

    logger.setLevel(config.logging.level);
    const std::string logPath =
        config.logging.file.empty() ? defaultLogPath().toStdString() : config.logging.file;
    if (!logger.openFile(logPath)) {
        logger.warning("Cannot write the log file " + logPath + ", logging to the console only");
    }
    logger.info("dartomat-detector " DARTOMAT_DETECTION_VERSION ", configuration " + configPath.toStdString());

    const common::DartomatProtocol protocol;
    DartDetector detector(config, logger);
    detector.setMessageHandler([&logger, &protocol](const common::DeviceMessage &message) {
        logger.info("-> " + protocol.encode(message));
    });

    if (!detector.start()) {
        return kExitCameraProblem;
    }
    if (parser.isSet(checkOption)) {
        logger.info("Check passed");
        return kExitOk;
    }

    // Signal handlers may do next to nothing, so they only set a flag.
    std::signal(SIGINT, requestStop);
    std::signal(SIGTERM, requestStop);
    QTimer stopTimer;
    QObject::connect(&stopTimer, &QTimer::timeout, &app, [] {
        if (gStopRequested) {
            QCoreApplication::quit();
        }
    });
    stopTimer.start(kStopCheckIntervalMs);

    logger.info("Running, stop with Ctrl+C (dart detection is not implemented yet)");
    const int exitCode = app.exec();
    detector.stop();
    logger.info("Stopped");
    return exitCode;
}

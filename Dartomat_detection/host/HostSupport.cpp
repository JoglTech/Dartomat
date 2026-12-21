#include "host/HostSupport.h"

#include <csignal>
#include <iostream>
#include <thread>

#include <QFile>
#include <QMetaObject>
#include <QStandardPaths>
#include <QTimer>

#include "config/ConfigFile.h"

namespace dartomat::detection {

namespace {

constexpr int kStopCheckIntervalMs = 200;

volatile std::sig_atomic_t gStopRequested = 0;

void requestStop(int)
{
    gStopRequested = 1;
}

} // namespace

QString defaultConfigPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
        + QStringLiteral("/dartomat/detector.json");
}

std::optional<DetectorConfig> loadConfigOrLog(const QString &path, Logger &logger)
{
    const ConfigLoadResult loaded = loadConfig(path);
    for (const std::string &warning : loaded.warnings) {
        logger.warning("Configuration: " + warning);
    }
    if (!loaded.config) {
        logger.error("Cannot use the configuration " + path.toStdString());
        for (const std::string &error : loaded.errors) {
            logger.error("  " + error);
        }
        if (!QFile::exists(path)) {
            logger.error("Create one with: dartomat-detector --init-config");
        }
    }
    return loaded.config;
}

void quitOnSignal(QCoreApplication &app)
{
    // Signal handlers may do next to nothing, so they only set a flag.
    std::signal(SIGINT, requestStop);
    std::signal(SIGTERM, requestStop);
    auto *timer = new QTimer(&app);
    QObject::connect(timer, &QTimer::timeout, &app, [] {
        if (gStopRequested) {
            QCoreApplication::quit();
        }
    });
    timer->start(kStopCheckIntervalMs);
}

void readConsole(QCoreApplication &app, const std::function<void(const std::string &)> &handler)
{
    // A plain thread is portable, unlike watching stdin's file descriptor.
    // It's still waiting for input when the program ends, hence detached.
    std::thread([&app, handler] {
        std::string line;
        while (std::getline(std::cin, line)) {
            QMetaObject::invokeMethod(&app, [handler, line] { handler(line); }, Qt::QueuedConnection);
        }
    }).detach();
}

} // namespace dartomat::detection

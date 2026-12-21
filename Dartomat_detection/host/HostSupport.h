#ifndef DARTOMAT_DETECTION_HOST_HOSTSUPPORT_H
#define DARTOMAT_DETECTION_HOST_HOSTSUPPORT_H

#include <functional>
#include <optional>
#include <string>

#include <QCoreApplication>
#include <QString>

#include "config/DetectorConfig.h"
#include "logging/Logger.h"

// What the command-line programs of the detection have in common.
namespace dartomat::detection {

inline constexpr int kExitOk = 0;
inline constexpr int kExitCameraProblem = 1;
inline constexpr int kExitConfigProblem = 2;

QString defaultConfigPath();

// Loads the configuration and logs everything that's wrong with it.
std::optional<DetectorConfig> loadConfigOrLog(const QString &path, Logger &logger);

// Ends the event loop on Ctrl+C or SIGTERM.
void quitOnSignal(QCoreApplication &app);

// Calls the handler in the event loop for every line typed on the console.
void readConsole(QCoreApplication &app, const std::function<void(const std::string &)> &handler);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_HOST_HOSTSUPPORT_H

#ifndef DARTOMAT_DETECTION_BLUETOOTH_APPLINK_H
#define DARTOMAT_DETECTION_BLUETOOTH_APPLINK_H

#include <functional>
#include <memory>
#include <vector>

#include <QElapsedTimer>
#include <QObject>
#include <QString>
#include <QTimer>

#include "bluetooth/LinePeripheral.h"
#include "logging/Logger.h"
#include "protocol/DartomatProtocol.h"
#include "protocol/DeviceMessage.h"

namespace dartomat::detection {

// Speaks the Dartomat protocol with the app: introduces the board, sends a
// heartbeat every few seconds and passes on what the detection reports.
// The detection carries on without an app; its messages are lost then,
// since a dart thrown before the app connected isn't part of its game.
class AppLink : public QObject
{
    Q_OBJECT

public:
    using MessageSource = std::function<std::vector<common::DeviceMessage>()>;

    // The logger must outlive the link.
    AppLink(std::unique_ptr<LinePeripheral> peripheral, const common::DeviceCapabilities &capabilities, Logger &logger,
            int heartbeatIntervalMs = 5000);

    // Set before start(). What an app has to know that connects now, e.g.
    // that a camera is missing.
    void setGreetingSource(MessageSource source);

    void start();

    // Can be called from any thread.
    void sendMessage(const common::DeviceMessage &message);

private:
    void send(const common::DeviceMessage &message, LogLevel level);
    void greet();
    void onLineReceived(const QString &line);
    void onError(const QString &message);

    std::unique_ptr<LinePeripheral> mPeripheral;
    common::DeviceCapabilities mCapabilities;
    Logger &mLogger;
    common::DartomatProtocol mProtocol;
    MessageSource mGreetingSource;
    QTimer mHeartbeatTimer;
    QElapsedTimer mSinceGreeting;
    QString mLastError;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_BLUETOOTH_APPLINK_H

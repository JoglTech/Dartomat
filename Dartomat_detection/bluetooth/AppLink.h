#ifndef DARTOMAT_DETECTION_BLUETOOTH_APPLINK_H
#define DARTOMAT_DETECTION_BLUETOOTH_APPLINK_H

#include <functional>
#include <memory>
#include <optional>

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
    using ProblemSource = std::function<std::optional<common::DeviceMessage>()>;
    using CommandHandler = std::function<void(const common::DeviceMessage &command)>;

    // The logger must outlive the link.
    AppLink(std::unique_ptr<LinePeripheral> peripheral, const common::DeviceCapabilities &capabilities, Logger &logger,
            int heartbeatIntervalMs = 5000, int reminderIntervalMs = 15000);

    // Set before start(). What keeps the detection from working at the
    // moment, e.g. a missing camera. The app is told when it connects, and
    // reminded in case a message got lost.
    void setProblemSource(ProblemSource source);
    // Set before start(). What the app asks for (CALIBRATE), called in the
    // link's thread.
    void setCommandHandler(CommandHandler handler);

    void start();

    bool isAppConnected() const;

    // Can be called from any thread.
    void sendMessage(const common::DeviceMessage &message);

private:
    void send(const common::DeviceMessage &message, LogLevel level);
    void greet();
    void sendProblem();
    void onLineReceived(const QString &line);
    void onError(const QString &message);

    std::unique_ptr<LinePeripheral> mPeripheral;
    common::DeviceCapabilities mCapabilities;
    Logger &mLogger;
    common::DartomatProtocol mProtocol;
    ProblemSource mProblemSource;
    CommandHandler mCommandHandler;
    QTimer mHeartbeatTimer;
    QTimer mReminderTimer;
    QElapsedTimer mSinceGreeting;
    QString mLastError;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_BLUETOOTH_APPLINK_H

#include "bluetooth/AppLink.h"

#include <utility>

namespace dartomat::detection {

AppLink::AppLink(std::unique_ptr<LinePeripheral> peripheral, const common::DeviceCapabilities &capabilities,
                 Logger &logger, int heartbeatIntervalMs, int reminderIntervalMs)
    : mPeripheral(std::move(peripheral))
    , mCapabilities(capabilities)
    , mLogger(logger)
{
    connect(mPeripheral.get(), &LinePeripheral::advertisingStarted, this,
            [this] { mLogger.info("Waiting for the app to connect"); });
    connect(mPeripheral.get(), &LinePeripheral::clientConnected, this, [this] {
        mLastError.clear();
        mLogger.info("App connected");
    });
    connect(mPeripheral.get(), &LinePeripheral::clientSubscribed, this, &AppLink::greet);
    connect(mPeripheral.get(), &LinePeripheral::clientDisconnected, this, [this] {
        mSinceGreeting.invalidate();
        mLogger.info("App disconnected");
    });
    connect(mPeripheral.get(), &LinePeripheral::lineReceived, this, &AppLink::onLineReceived);
    connect(mPeripheral.get(), &LinePeripheral::errorOccurred, this, &AppLink::onError);

    mHeartbeatTimer.setInterval(heartbeatIntervalMs);
    connect(&mHeartbeatTimer, &QTimer::timeout, this, [this] {
        if (mPeripheral->isClientSubscribed()) {
            send(common::DeviceMessage::heartbeat(), LogLevel::Debug);
        }
    });
    mReminderTimer.setInterval(reminderIntervalMs);
    connect(&mReminderTimer, &QTimer::timeout, this, &AppLink::sendProblem);
}

void AppLink::setProblemSource(ProblemSource source)
{
    mProblemSource = std::move(source);
}

void AppLink::setCommandHandler(CommandHandler handler)
{
    mCommandHandler = std::move(handler);
}

void AppLink::start()
{
    mHeartbeatTimer.start();
    mReminderTimer.start();
    mPeripheral->start();
}

bool AppLink::isAppConnected() const
{
    return mPeripheral->isClientSubscribed();
}

void AppLink::sendMessage(const common::DeviceMessage &message)
{
    QMetaObject::invokeMethod(this, [this, message] { send(message, LogLevel::Info); }, Qt::QueuedConnection);
}

void AppLink::send(const common::DeviceMessage &message, LogLevel level)
{
    const std::string line = mProtocol.encode(message);
    if (mPeripheral->sendLine(line)) {
        mLogger.log(level, "-> " + line);
    } else {
        mLogger.log(level, "(no app connected) " + line);
    }
}

void AppLink::greet()
{
    mSinceGreeting.start();
    send(common::DeviceMessage::capabilities(mCapabilities), LogLevel::Info);
    sendProblem();
    mReminderTimer.start();
}

void AppLink::sendProblem()
{
    if (!mProblemSource || !mPeripheral->isClientSubscribed()) {
        return;
    }
    if (const auto problem = mProblemSource()) {
        send(*problem, LogLevel::Info);
    }
}

void AppLink::onLineReceived(const QString &line)
{
    // The app sends a HEARTBEAT once, right after connecting. If it comes
    // while the last connection seems to be alive, the end of that one
    // went unnoticed.
    constexpr qint64 kSameConnectionMs = 3000;
    mLogger.debug("<- " + line.toStdString());
    const auto message = mProtocol.decode(line.toStdString());
    if (message && message->getType() == common::DeviceMessageType::Heartbeat && mSinceGreeting.isValid()
        && mSinceGreeting.hasExpired(kSameConnectionMs)) {
        greet();
    }
    if (message && message->getType() == common::DeviceMessageType::Calibrate) {
        mLogger.info("The app asks to calibrate the cameras anew");
        if (mCommandHandler) {
            mCommandHandler(*message);
        }
    }
}

void AppLink::onError(const QString &message)
{
    // It is retried every few seconds; don't fill the log with that.
    if (message != mLastError) {
        mLastError = message;
        mLogger.error(message.toStdString() + ", trying again");
    }
}

} // namespace dartomat::detection

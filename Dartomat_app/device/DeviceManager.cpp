#include "device/DeviceManager.h"

#include <QBluetoothAddress>
#include <QBluetoothUuid>

#include "protocol/DeviceMessage.h"

namespace dartomat::device {

DeviceManager::DeviceManager(const QList<DeviceTransport *> &transports, QObject *parent)
    : QObject(parent)
    , mTransports(transports)
    , mActiveTransport(nullptr)
    , mPendingScans(0)
    , mProtocol()
    , mState(DeviceConnectionState::Disconnected)
    , mAutoReconnectEnabled(false)
    , mReconnectTimer(new QTimer(this))
{
    Q_ASSERT(!mTransports.isEmpty());
    mReconnectTimer->setSingleShot(true);
    connect(mReconnectTimer, &QTimer::timeout, this, &DeviceManager::onReconnectTimerTimeout);

    for (DeviceTransport *transport : mTransports) {
        transport->setParent(this);

        connect(transport, &DeviceTransport::deviceFound, this, [this, transport](const QBluetoothDeviceInfo &device) {
            mTransportByDeviceId.insert(deviceIdOf(device), transport);
            emit deviceFound(device);
        });
        connect(transport, &DeviceTransport::scanFinished, this, [this] {
            // One scan runs per transport; report "finished" once all are.
            if (mPendingScans > 0 && --mPendingScans == 0) {
                emit scanFinished();
            }
        });
        connect(transport, &DeviceTransport::errorOccurred, this, &DeviceManager::transportError);
        connect(transport, &DeviceTransport::connected, this, [this, transport] { onTransportConnected(transport); });
        connect(transport, &DeviceTransport::disconnected, this, [this, transport] { onTransportDisconnected(transport); });
        connect(transport, &DeviceTransport::dataReceived, this, [this, transport](const QByteArray &data) {
            onDataReceived(transport, data);
        });
    }
}

DeviceManager::~DeviceManager() = default;

void DeviceManager::startScan()
{
    mPendingScans = static_cast<int>(mTransports.size());
    for (DeviceTransport *transport : mTransports) {
        transport->startScan();
    }
}

void DeviceManager::stopScan()
{
    mPendingScans = 0;
    for (DeviceTransport *transport : mTransports) {
        transport->stopScan();
    }
}

void DeviceManager::connectToDevice(const QBluetoothDeviceInfo &device)
{
    // Unknown devices (not found by a scan in this session) go to the
    // first transport, i.e. real Bluetooth.
    DeviceTransport *transport = mTransportByDeviceId.value(deviceIdOf(device), mTransports.first());
    if (mActiveTransport && mActiveTransport != transport) {
        DeviceTransport *previous = mActiveTransport;
        mActiveTransport = nullptr; // so its disconnected() isn't taken for a drop
        previous->disconnectFromDevice();
    }

    mActiveTransport = transport;
    mLastDevice = device;
    mAutoReconnectEnabled = true;
    mReconnectTimer->stop();
    mReceiveBuffer.clear();

    setConnectionState(DeviceConnectionState::Connecting);
    transport->connectToDevice(device);
}

void DeviceManager::disconnectFromDevice()
{
    mAutoReconnectEnabled = false;
    mReconnectTimer->stop();

    if (mActiveTransport) {
        mActiveTransport->disconnectFromDevice();
    }
    setConnectionState(DeviceConnectionState::Disconnected);
}

DeviceConnectionState DeviceManager::getConnectionState() const
{
    return mState;
}

const QBluetoothDeviceInfo &DeviceManager::getCurrentDevice() const
{
    return mLastDevice;
}

QString DeviceManager::deviceIdOf(const QBluetoothDeviceInfo &device)
{
    if (!device.deviceUuid().isNull()) {
        return device.deviceUuid().toString();
    }
    return device.address().toString();
}

bool DeviceManager::sendMessage(const common::DeviceMessage &message)
{
    if (!mActiveTransport || mState != DeviceConnectionState::Connected) {
        return false;
    }
    return mActiveTransport->sendData(QByteArray::fromStdString(mProtocol.encode(message)) + '\n');
}

void DeviceManager::onTransportConnected(DeviceTransport *transport)
{
    if (transport != mActiveTransport) {
        return;
    }
    mReconnectTimer->stop();
    // A partial line from before a drop must not be glued to new data.
    mReceiveBuffer.clear();
    // Greet the board. A Linux/BlueZ board (the detection on the Pi) isn't
    // told that the app turned notifications on; it only notices the app
    // once something is written to it.
    transport->sendData(QByteArray::fromStdString(mProtocol.encode(common::DeviceMessage::heartbeat())) + '\n');
    setConnectionState(DeviceConnectionState::Connected);
}

void DeviceManager::onTransportDisconnected(DeviceTransport *transport)
{
    if (transport != mActiveTransport) {
        return;
    }
    setConnectionState(DeviceConnectionState::Disconnected);

    if (mAutoReconnectEnabled) {
        mReconnectTimer->start(kReconnectIntervalMs);
    }
}

void DeviceManager::onReconnectTimerTimeout()
{
    if (!mAutoReconnectEnabled || !mLastDevice.isValid() || !mActiveTransport) {
        return;
    }

    setConnectionState(DeviceConnectionState::Connecting);
    mActiveTransport->connectToDevice(mLastDevice);
}

void DeviceManager::onDataReceived(DeviceTransport *transport, const QByteArray &data)
{
    if (transport != mActiveTransport) {
        return;
    }
    mReceiveBuffer.append(data);

    int newlineIndex = mReceiveBuffer.indexOf('\n');
    while (newlineIndex != -1) {
        QByteArray lineBytes = mReceiveBuffer.left(newlineIndex);
        mReceiveBuffer.remove(0, newlineIndex + 1);

        if (!lineBytes.isEmpty() && lineBytes.endsWith('\r')) {
            lineBytes.chop(1);
        }

        if (!lineBytes.isEmpty()) {
            handleLine(lineBytes.toStdString());
        }

        newlineIndex = mReceiveBuffer.indexOf('\n');
    }
}

void DeviceManager::setConnectionState(DeviceConnectionState state)
{
    if (mState == state) {
        return;
    }

    mState = state;
    emit connectionStateChanged(mState);
}

void DeviceManager::handleLine(const std::string &line)
{
    const auto message = mProtocol.decode(line);
    if (!message) {
        // Not a recognizable message -- drop it.
        return;
    }

    switch (message->getType()) {
    case common::DeviceMessageType::Hit:
        emit hitReceived(message->getHitSector(), message->getHitRing(), message->getHitDistance());
        break;

    case common::DeviceMessageType::Capabilities:
        emit capabilitiesReceived(message->getCapabilities());
        break;

    case common::DeviceMessageType::Heartbeat:
        // Keep-alive only, no payload -- nothing for callers to react to.
        break;

    case common::DeviceMessageType::Error:
        emit deviceErrorReceived(message->getErrorCode(), QString::fromStdString(message->getErrorMessage()));
        break;

    case common::DeviceMessageType::Takeout:
        emit takeoutReceived();
        break;

    case common::DeviceMessageType::Problem:
        emit deviceProblemReceived(message->getErrorCode(), QString::fromStdString(message->getErrorMessage()));
        break;

    case common::DeviceMessageType::Ready:
        emit deviceReady();
        break;

    case common::DeviceMessageType::Calibrate:
        // Goes from the app to the device only.
        break;
    }
}

} // namespace dartomat::device
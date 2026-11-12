#include "device/DeviceManager.h"

#include "core/protocol/DeviceMessage.h"

namespace dartomat::device {

DeviceManager::DeviceManager(QObject *parent)
    : QObject(parent)
    , mBluetoothManager()
    , mProtocol()
    , mState(DeviceConnectionState::Disconnected)
    , mAutoReconnectEnabled(false)
    , mReconnectTimer(new QTimer(this))
{
    mReconnectTimer->setSingleShot(true);

    connect(&mBluetoothManager, &BluetoothManager::deviceFound, this, &DeviceManager::deviceFound);
    connect(&mBluetoothManager, &BluetoothManager::scanFinished, this, &DeviceManager::scanFinished);
    connect(&mBluetoothManager, &BluetoothManager::connected, this, &DeviceManager::onBluetoothConnected);
    connect(&mBluetoothManager, &BluetoothManager::disconnected, this, &DeviceManager::onBluetoothDisconnected);
    connect(&mBluetoothManager, &BluetoothManager::dataReceived, this, &DeviceManager::onDataReceived);
    connect(mReconnectTimer, &QTimer::timeout, this, &DeviceManager::onReconnectTimerTimeout);
}

DeviceManager::~DeviceManager() = default;

void DeviceManager::startScan()
{
    mBluetoothManager.startScan();
}

void DeviceManager::stopScan()
{
    mBluetoothManager.stopScan();
}

void DeviceManager::connectToDevice(const QBluetoothDeviceInfo &device)
{
    mLastDevice = device;
    mAutoReconnectEnabled = true;
    mReconnectTimer->stop();

    setConnectionState(DeviceConnectionState::Connecting);
    mBluetoothManager.connectToDevice(device);
}

void DeviceManager::disconnectFromDevice()
{
    mAutoReconnectEnabled = false;
    mReconnectTimer->stop();

    mBluetoothManager.disconnectFromDevice();
    setConnectionState(DeviceConnectionState::Disconnected);
}

DeviceConnectionState DeviceManager::getConnectionState() const
{
    return mState;
}

void DeviceManager::onBluetoothConnected()
{
    mReconnectTimer->stop();
    setConnectionState(DeviceConnectionState::Connected);
}

void DeviceManager::onBluetoothDisconnected()
{
    setConnectionState(DeviceConnectionState::Disconnected);

    if (mAutoReconnectEnabled) {
        mReconnectTimer->start(kReconnectIntervalMs);
    }
}

void DeviceManager::onReconnectTimerTimeout()
{
    if (!mAutoReconnectEnabled || !mLastDevice.isValid()) {
        return;
    }

    setConnectionState(DeviceConnectionState::Connecting);
    mBluetoothManager.connectToDevice(mLastDevice);
}

void DeviceManager::onDataReceived(const QByteArray &data)
{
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
    case core::DeviceMessageType::Hit:
        emit hitReceived(message->getHitSector(), message->getHitRing());
        break;

    case core::DeviceMessageType::Capabilities:
        emit capabilitiesReceived(message->getCapabilities());
        break;

    case core::DeviceMessageType::Heartbeat:
        // Keep-alive only, no payload -- nothing for callers to react to.
        break;

    case core::DeviceMessageType::Error:
        emit deviceErrorReceived(message->getErrorCode(), QString::fromStdString(message->getErrorMessage()));
        break;

    case core::DeviceMessageType::Takeout:
        emit takeoutReceived();
        break;
    }
}

} // namespace dartomat::device
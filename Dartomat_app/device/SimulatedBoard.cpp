#include "device/SimulatedBoard.h"

#include <QBluetoothUuid>
#include <QTimer>

#include "protocol/DeviceCapabilities.h"
#include "protocol/DeviceMessage.h"

namespace dartomat::device {

namespace {

const QBluetoothUuid kSimulatorUuid(QStringLiteral("{d4a7c0de-5157-4b0a-9d00-000000000001}"));

} // namespace

SimulatedBoard::SimulatedBoard(QObject *parent)
    : DeviceTransport(parent)
    , mEnabled(false)
    , mConnected(false)
    , mConnecting(false)
    , mUnreachableUntil(0)
{
}

SimulatedBoard::~SimulatedBoard() = default;

QBluetoothDeviceInfo SimulatedBoard::deviceInfo()
{
    QBluetoothDeviceInfo info(kSimulatorUuid, QStringLiteral("Dartomat Simulator"), 0);
    info.setCoreConfigurations(QBluetoothDeviceInfo::LowEnergyCoreConfiguration);
    return info;
}

bool SimulatedBoard::isSimulator(const QBluetoothDeviceInfo &device)
{
    return device.deviceUuid() == kSimulatorUuid;
}

void SimulatedBoard::setEnabled(bool enabled)
{
    mEnabled = enabled;
}

bool SimulatedBoard::isEnabled() const
{
    return mEnabled;
}

void SimulatedBoard::startScan()
{
    // Asynchronous like a real scan, so callers see the same signal order.
    QTimer::singleShot(0, this, [this] {
        if (mEnabled) {
            emit deviceFound(deviceInfo());
        }
        emit scanFinished();
    });
}

void SimulatedBoard::stopScan()
{
}

void SimulatedBoard::connectToDevice(const QBluetoothDeviceInfo &device)
{
    if (!isSimulator(device) || mConnected || mConnecting) {
        return;
    }

    mConnecting = true;
    QTimer::singleShot(kConnectDelayMs, this, [this] {
        if (!mConnecting) {
            return; // disconnectFromDevice() was called meanwhile
        }
        mConnecting = false;

        if (!mUnreachableUntil.hasExpired()) {
            emit errorOccurred(QStringLiteral("Simulated board out of range"));
            emit disconnected();
            return;
        }

        mConnected = true;
        emit connected();

        // The handshake every real board sends right after connecting.
        common::DeviceCapabilities capabilities;
        capabilities.deviceId = "SIM-0001";
        capabilities.firmwareVersion = "sim-1.0";
        capabilities.protocolVersion = "1";
        capabilities.boardModel = "Simulator";
        capabilities.batteryPercent = 100;
        capabilities.supportedRings = { core::Ring::Miss, core::Ring::Single, core::Ring::Double,
                                        core::Ring::Treble, core::Ring::OuterBull, core::Ring::InnerBull };
        sendLine(mProtocol.encode(common::DeviceMessage::capabilities(capabilities)));
    });
}

void SimulatedBoard::disconnectFromDevice()
{
    const bool wasActive = mConnected || mConnecting;
    mConnected = false;
    mConnecting = false;
    if (wasActive) {
        emit disconnected();
    }
}

bool SimulatedBoard::isConnected() const
{
    return mConnected;
}

bool SimulatedBoard::sendData(const QByteArray &)
{
    // The simulated board accepts (and ignores) app -> device data.
    return mConnected;
}

void SimulatedBoard::simulateHit(int sector, core::Ring ring)
{
    sendLine(mProtocol.encode(common::DeviceMessage::hit(sector, ring)));
}

void SimulatedBoard::simulateTakeout()
{
    sendLine(mProtocol.encode(common::DeviceMessage::takeout()));
}

void SimulatedBoard::simulateError(int code, const std::string &message)
{
    sendLine(mProtocol.encode(common::DeviceMessage::error(code, message)));
}

void SimulatedBoard::simulateProblem(int code, const std::string &message)
{
    sendLine(mProtocol.encode(common::DeviceMessage::problem(code, message)));
}

void SimulatedBoard::simulateReady()
{
    sendLine(mProtocol.encode(common::DeviceMessage::ready()));
}

void SimulatedBoard::simulateConnectionLoss(int unreachableMs)
{
    if (!mConnected) {
        return;
    }
    mUnreachableUntil.setRemainingTime(unreachableMs);
    mConnected = false;
    emit disconnected();
}

void SimulatedBoard::sendRaw(const QByteArray &bytes)
{
    if (mConnected) {
        emit dataReceived(bytes);
    }
}

void SimulatedBoard::sendLine(const std::string &line)
{
    if (!mConnected) {
        return;
    }
    // Real BLE delivers a line in several small notifications; do the same
    // so the receiver's reassembly is exercised.
    const QByteArray bytes = QByteArray::fromStdString(line) + '\n';
    for (qsizetype offset = 0; offset < bytes.size(); offset += kChunkSize) {
        emit dataReceived(bytes.mid(offset, kChunkSize));
    }
}

} // namespace dartomat::device

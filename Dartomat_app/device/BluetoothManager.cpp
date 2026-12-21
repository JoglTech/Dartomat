#include "device/BluetoothManager.h"

#include <QCoreApplication>
#include <QLowEnergyDescriptor>
#include <QPermissions>

namespace dartomat::device {

namespace {

// Nordic UART Service (NUS) UUIDs -- a de-facto standard for exposing a
// BLE peripheral as a serial-like RX/TX pair. Naming below is from the
// app's point of view: we write to the device's RX characteristic and
// get notified on the device's TX characteristic.
const QBluetoothUuid kUartServiceUuid(QStringLiteral("{6E400001-B5A3-F393-E0A9-E50E24DCCA9E}"));
const QBluetoothUuid kWriteCharacteristicUuid(QStringLiteral("{6E400002-B5A3-F393-E0A9-E50E24DCCA9E}"));
const QBluetoothUuid kNotifyCharacteristicUuid(QStringLiteral("{6E400003-B5A3-F393-E0A9-E50E24DCCA9E}"));

} // namespace

BluetoothManager::BluetoothManager(QObject *parent)
    : DeviceTransport(parent)
    , mDiscoveryAgent(nullptr)
    , mAskingPermission(false)
    , mController(nullptr)
    , mUartService(nullptr)
{
}

BluetoothManager::~BluetoothManager()
{
    resetConnectionState();
}

void BluetoothManager::startScan()
{
    if (mDiscoveryAgent || mAskingPermission) {
        return;
    }

    // Android 12+ and iOS only allow scanning once the user agreed; asking
    // first shows the OS prompt instead of failing the scan.
    QBluetoothPermission permission;
    permission.setCommunicationModes(QBluetoothPermission::Access);
    switch (qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Granted:
        startDiscovery();
        return;
    case Qt::PermissionStatus::Undetermined:
        mAskingPermission = true;
        qApp->requestPermission(permission, this, [this](const QPermission &answer) {
            mAskingPermission = false;
            if (answer.status() == Qt::PermissionStatus::Granted) {
                startDiscovery();
            } else {
                emit errorOccurred(QStringLiteral("Bluetooth permission denied"));
                emit scanFinished();
            }
        });
        return;
    case Qt::PermissionStatus::Denied:
        emit errorOccurred(QStringLiteral("Bluetooth permission denied -- allow it in the system settings"));
        emit scanFinished();
        return;
    }
}

void BluetoothManager::startDiscovery()
{
    mDiscoveryAgent = new QBluetoothDeviceDiscoveryAgent(this);

    connect(mDiscoveryAgent, &QBluetoothDeviceDiscoveryAgent::deviceDiscovered,
            this, &BluetoothManager::onDeviceDiscovered);
    connect(mDiscoveryAgent, &QBluetoothDeviceDiscoveryAgent::finished,
            this, &BluetoothManager::scanFinished);
    connect(mDiscoveryAgent, &QBluetoothDeviceDiscoveryAgent::errorOccurred,
            this, &BluetoothManager::onDiscoveryErrorOccurred);

    mDiscoveryAgent->start(QBluetoothDeviceDiscoveryAgent::LowEnergyMethod);
}

void BluetoothManager::stopScan()
{
    if (!mDiscoveryAgent) {
        return;
    }

    mDiscoveryAgent->stop();
    mDiscoveryAgent->deleteLater();
    mDiscoveryAgent = nullptr;
}

void BluetoothManager::connectToDevice(const QBluetoothDeviceInfo &device)
{
    resetConnectionState();

    mController = QLowEnergyController::createCentral(device, this);

    connect(mController, &QLowEnergyController::connected, this, &BluetoothManager::onControllerConnected);
    connect(mController, &QLowEnergyController::disconnected, this, &BluetoothManager::onControllerDisconnected);
    connect(mController, &QLowEnergyController::errorOccurred, this, &BluetoothManager::onControllerErrorOccurred);
    connect(mController, &QLowEnergyController::discoveryFinished, this, &BluetoothManager::onServiceDiscoveryFinished);

    mController->connectToDevice();
}

void BluetoothManager::disconnectFromDevice()
{
    if (mController) {
        mController->disconnectFromDevice();
    }
}

bool BluetoothManager::isConnected() const
{
    return mWriteCharacteristic.isValid() && mNotifyCharacteristic.isValid();
}

bool BluetoothManager::sendData(const QByteArray &data)
{
    if (!mUartService || !mWriteCharacteristic.isValid()) {
        return false;
    }

    mUartService->writeCharacteristic(mWriteCharacteristic, data, QLowEnergyService::WriteWithoutResponse);
    return true;
}

void BluetoothManager::onDeviceDiscovered(const QBluetoothDeviceInfo &device)
{
    if (device.serviceUuids().contains(kUartServiceUuid)) {
        emit deviceFound(device);
    }
}

void BluetoothManager::onDiscoveryErrorOccurred(QBluetoothDeviceDiscoveryAgent::Error error)
{
    switch (error) {
    case QBluetoothDeviceDiscoveryAgent::PoweredOffError:
        emit errorOccurred(QStringLiteral("Bluetooth is turned off"));
        break;
    case QBluetoothDeviceDiscoveryAgent::MissingPermissionsError:
        emit errorOccurred(QStringLiteral("Bluetooth permission denied"));
        break;
    default:
        emit errorOccurred(QStringLiteral("Device discovery failed"));
        break;
    }
    // The agent doesn't emit finished() after an error, but the scan is over.
    if (mDiscoveryAgent) {
        mDiscoveryAgent->deleteLater();
        mDiscoveryAgent = nullptr;
        emit scanFinished();
    }
}

void BluetoothManager::onControllerConnected()
{
    mController->discoverServices();
}

void BluetoothManager::onControllerDisconnected()
{
    resetConnectionState();
    emit disconnected();
}

void BluetoothManager::onControllerErrorOccurred(QLowEnergyController::Error error)
{
    Q_UNUSED(error);
    failConnection(QStringLiteral("Bluetooth connection error"));
}

void BluetoothManager::onServiceDiscoveryFinished()
{
    mUartService = mController->createServiceObject(kUartServiceUuid, this);
    if (!mUartService) {
        failConnection(QStringLiteral("Device does not offer the Dartomat UART service"));
        return;
    }

    connect(mUartService, &QLowEnergyService::stateChanged, this, &BluetoothManager::onServiceStateChanged);
    connect(mUartService, &QLowEnergyService::characteristicChanged, this, &BluetoothManager::onCharacteristicChanged);
    connect(mUartService, &QLowEnergyService::errorOccurred, this, &BluetoothManager::onServiceErrorOccurred);

    mUartService->discoverDetails();
}

void BluetoothManager::onServiceStateChanged(QLowEnergyService::ServiceState state)
{
    if (state != QLowEnergyService::RemoteServiceDiscovered) {
        return;
    }

    mWriteCharacteristic = mUartService->characteristic(kWriteCharacteristicUuid);
    mNotifyCharacteristic = mUartService->characteristic(kNotifyCharacteristicUuid);

    if (!mWriteCharacteristic.isValid() || !mNotifyCharacteristic.isValid()) {
        failConnection(QStringLiteral("Device's UART service is missing the expected characteristics"));
        return;
    }

    const QLowEnergyDescriptor notifyDescriptor =
        mNotifyCharacteristic.descriptor(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration);
    if (notifyDescriptor.isValid()) {
        mUartService->writeDescriptor(notifyDescriptor, QByteArray::fromHex("0100"));
    }

    emit connected();
}

void BluetoothManager::onCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &value)
{
    if (characteristic.uuid() == kNotifyCharacteristicUuid) {
        emit dataReceived(value);
    }
}

void BluetoothManager::onServiceErrorOccurred(QLowEnergyService::ServiceError error)
{
    Q_UNUSED(error);
    failConnection(QStringLiteral("Bluetooth service error"));
}

void BluetoothManager::failConnection(const QString &message)
{
    emit errorOccurred(message);
    resetConnectionState();
    emit disconnected();
}

void BluetoothManager::resetConnectionState()
{
    if (mUartService) {
        mUartService->deleteLater();
        mUartService = nullptr;
    }
    if (mController) {
        mController->deleteLater();
        mController = nullptr;
    }
    mWriteCharacteristic = QLowEnergyCharacteristic();
    mNotifyCharacteristic = QLowEnergyCharacteristic();
}

} // namespace dartomat::device
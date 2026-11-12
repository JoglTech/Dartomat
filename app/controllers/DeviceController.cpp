#include "app/controllers/DeviceController.h"

#include <QJSEngine>
#include <QQmlEngine>
#include <QVariantMap>

#include "app/controllers/SettingsController.h"

namespace dartomat::app {

DeviceController *DeviceController::sInstance = nullptr;

DeviceController::DeviceController(SettingsController *settings, QObject *parent)
    : QObject(parent)
    , mDeviceManager()
    , mSettings(settings)
    , mScanning(false)
    , mAutoConnectPending(false)
    , mBatteryPercent(-1)
{
    connect(&mDeviceManager, &device::DeviceManager::deviceFound, this, &DeviceController::onDeviceFound);
    connect(&mDeviceManager, &device::DeviceManager::scanFinished, this, &DeviceController::onScanFinished);
    connect(&mDeviceManager, &device::DeviceManager::connectionStateChanged, this, &DeviceController::onConnectionStateChanged);
    connect(&mDeviceManager, &device::DeviceManager::hitReceived, this, &DeviceController::onHitReceived);
    connect(&mDeviceManager, &device::DeviceManager::capabilitiesReceived, this, &DeviceController::onCapabilitiesReceived);
    connect(&mDeviceManager, &device::DeviceManager::deviceErrorReceived, this, &DeviceController::onDeviceErrorReceived);
    connect(&mDeviceManager, &device::DeviceManager::takeoutReceived, this, &DeviceController::takeoutReceived);
}

DeviceController::~DeviceController()
{
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void DeviceController::setInstance(DeviceController *instance)
{
    sInstance = instance;
}

DeviceController *DeviceController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT_X(sInstance, "DeviceController::create", "setInstance() must be called before QML loads");
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

DeviceController::ConnectionState DeviceController::getConnectionState() const
{
    return static_cast<ConnectionState>(mDeviceManager.getConnectionState());
}

bool DeviceController::isScanning() const
{
    return mScanning;
}

QVariantList DeviceController::getDevices() const
{
    QVariantList devices;
    devices.reserve(mDevices.size());
    for (const auto &device : mDevices) {
        devices.append(QVariantMap {
            { QStringLiteral("id"), deviceIdOf(device) },
            { QStringLiteral("name"), device.name() },
        });
    }
    return devices;
}

QString DeviceController::getDeviceName() const
{
    return mDeviceName;
}

QString DeviceController::getBoardModel() const
{
    return mBoardModel;
}

QString DeviceController::getFirmwareVersion() const
{
    return mFirmwareVersion;
}

int DeviceController::getBatteryPercent() const
{
    return mBatteryPercent;
}

QString DeviceController::getLastError() const
{
    return mLastError;
}

void DeviceController::startAutoConnect()
{
    if (!mSettings || !mSettings->getAutoConnectDevice() || mSettings->getLastDeviceId().isEmpty()) {
        return;
    }
    mAutoConnectPending = true;
    startScan();
}

void DeviceController::startScan()
{
    if (mScanning) {
        return;
    }
    mDevices.clear();
    emit devicesChanged();
    setLastError(QString());

    setScanning(true);
    mDeviceManager.startScan();
}

void DeviceController::stopScan()
{
    if (!mScanning) {
        return;
    }
    mDeviceManager.stopScan();
    mAutoConnectPending = false;
    setScanning(false);
}

void DeviceController::connectToDevice(int deviceIndex)
{
    if (deviceIndex < 0 || deviceIndex >= mDevices.size()) {
        return;
    }
    mAutoConnectPending = false;
    connectTo(mDevices.at(deviceIndex));
}

void DeviceController::disconnectFromDevice()
{
    mAutoConnectPending = false;
    mDeviceManager.disconnectFromDevice();
}

void DeviceController::connectTo(const QBluetoothDeviceInfo &device)
{
    if (mScanning) {
        stopScan();
    }
    setLastError(QString());
    mConnectingDevice = device;
    mDeviceManager.connectToDevice(device);
}

void DeviceController::onDeviceFound(const QBluetoothDeviceInfo &device)
{
    const QString id = deviceIdOf(device);
    for (const auto &known : mDevices) {
        if (deviceIdOf(known) == id) {
            return;
        }
    }
    mDevices.append(device);
    emit devicesChanged();

    if (mAutoConnectPending && mSettings && id == mSettings->getLastDeviceId()) {
        mAutoConnectPending = false;
        connectTo(device);
    }
}

void DeviceController::onScanFinished()
{
    mAutoConnectPending = false;
    setScanning(false);
}

void DeviceController::onConnectionStateChanged(device::DeviceConnectionState state)
{
    if (state == device::DeviceConnectionState::Connected) {
        mDeviceName = mConnectingDevice.name();
        if (mSettings) {
            mSettings->setLastDeviceId(deviceIdOf(mConnectingDevice));
        }
        emit deviceInfoChanged();
    } else if (state == device::DeviceConnectionState::Disconnected) {
        // Automatic reconnect attempts go through Connecting, not here, so
        // the device info survives a short drop and is only cleared once
        // the connection is really gone.
        mDeviceName.clear();
        mBoardModel.clear();
        mFirmwareVersion.clear();
        mBatteryPercent = -1;
        emit deviceInfoChanged();
    }
    emit connectionStateChanged();
}

void DeviceController::onHitReceived(int sector, core::Ring ring)
{
    emit hitReceived(sector, static_cast<int>(ring));
}

void DeviceController::onCapabilitiesReceived(const core::DeviceCapabilities &capabilities)
{
    mBoardModel = QString::fromStdString(capabilities.boardModel);
    mFirmwareVersion = QString::fromStdString(capabilities.firmwareVersion);
    mBatteryPercent = capabilities.batteryPercent;
    emit deviceInfoChanged();
}

void DeviceController::onDeviceErrorReceived(int code, const QString &message)
{
    setLastError(message);
    emit deviceErrorReceived(code, message);
}

QString DeviceController::deviceIdOf(const QBluetoothDeviceInfo &device)
{
    // macOS/iOS never expose BLE MAC addresses -- only a per-host UUID.
    if (!device.deviceUuid().isNull()) {
        return device.deviceUuid().toString();
    }
    return device.address().toString();
}

void DeviceController::setScanning(bool scanning)
{
    if (mScanning == scanning) {
        return;
    }
    mScanning = scanning;
    emit scanningChanged();
}

void DeviceController::setLastError(const QString &error)
{
    if (mLastError == error) {
        return;
    }
    mLastError = error;
    emit lastErrorChanged();
}

} // namespace dartomat::app

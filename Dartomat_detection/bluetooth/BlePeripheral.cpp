#include "bluetooth/BlePeripheral.h"

#include <QBluetoothUuid>
#include <QLowEnergyAdvertisingData>
#include <QLowEnergyAdvertisingParameters>
#include <QLowEnergyCharacteristicData>
#include <QLowEnergyDescriptorData>
#include <QLowEnergyServiceData>

namespace dartomat::detection {

namespace {

// Same UUIDs as the app's BluetoothManager. Naming here is from the
// device's point of view: TX = device -> app (notify), RX = app -> device.
const QBluetoothUuid kUartServiceUuid(QStringLiteral("{6E400001-B5A3-F393-E0A9-E50E24DCCA9E}"));
const QBluetoothUuid kRxCharacteristicUuid(QStringLiteral("{6E400002-B5A3-F393-E0A9-E50E24DCCA9E}"));
const QBluetoothUuid kTxCharacteristicUuid(QStringLiteral("{6E400003-B5A3-F393-E0A9-E50E24DCCA9E}"));

constexpr int kSubscribeFallbackMs = 1500;
constexpr int kRetryMs = 10000;
constexpr int kMaxValueLength = 512;

QLowEnergyServiceData makeUartService()
{
    QLowEnergyCharacteristicData tx;
    tx.setUuid(kTxCharacteristicUuid);
    tx.setProperties(QLowEnergyCharacteristic::Notify);
    tx.setValueLength(0, kMaxValueLength);
    tx.addDescriptor(QLowEnergyDescriptorData(QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration,
                                              QByteArray(2, 0)));

    QLowEnergyCharacteristicData rx;
    rx.setUuid(kRxCharacteristicUuid);
    rx.setProperties(QLowEnergyCharacteristic::Write | QLowEnergyCharacteristic::WriteNoResponse);
    rx.setValueLength(0, kMaxValueLength);

    QLowEnergyServiceData service;
    service.setType(QLowEnergyServiceData::ServiceTypePrimary);
    service.setUuid(kUartServiceUuid);
    service.addCharacteristic(tx);
    service.addCharacteristic(rx);
    return service;
}

} // namespace

BlePeripheral::BlePeripheral(const QString &advertisedName, QObject *parent)
    : LinePeripheral(parent)
    , mAdvertisedName(advertisedName)
    , mClientConnected(false)
    , mSubscribed(false)
{
    mSubscribeFallbackTimer.setSingleShot(true);
    mSubscribeFallbackTimer.setInterval(kSubscribeFallbackMs);
    connect(&mSubscribeFallbackTimer, &QTimer::timeout, this, &BlePeripheral::markSubscribed);
    mRetryTimer.setSingleShot(true);
    mRetryTimer.setInterval(kRetryMs);
    connect(&mRetryTimer, &QTimer::timeout, this, &BlePeripheral::setUpController);
}

BlePeripheral::~BlePeripheral() = default;

void BlePeripheral::start()
{
    setUpController();
}

bool BlePeripheral::isClientSubscribed() const
{
    return mSubscribed;
}

bool BlePeripheral::sendLine(const std::string &line)
{
    if (!mSubscribed || !mService) {
        return false;
    }

    const QLowEnergyCharacteristic tx = mService->characteristic(kTxCharacteristicUuid);
    const QByteArray bytes = QByteArray::fromStdString(line) + '\n';
    for (qsizetype offset = 0; offset < bytes.size(); offset += kChunkSize) {
        mService->writeCharacteristic(tx, bytes.mid(offset, kChunkSize));
    }
    return true;
}

void BlePeripheral::setUpController()
{
    // Order matters: the service must go before the controller that owns it.
    mService.reset();
    mController.reset(QLowEnergyController::createPeripheral());
    mClientConnected = false;
    mSubscribed = false;
    mReceiveBuffer.clear();

    connect(mController.get(), &QLowEnergyController::connected, this, &BlePeripheral::onConnected);
    // Qt's BlueZ D-Bus backend never emits connected() for a peripheral, it
    // only changes the state. onConnected() ignores the second report on
    // backends that do both.
    connect(mController.get(), &QLowEnergyController::stateChanged, this,
            [this](QLowEnergyController::ControllerState state) {
                if (state == QLowEnergyController::ConnectedState) {
                    onConnected();
                }
            });
    connect(mController.get(), &QLowEnergyController::disconnected, this, &BlePeripheral::onDisconnected);
    connect(mController.get(), &QLowEnergyController::errorOccurred, this, [this](QLowEnergyController::Error error) {
        onError(QStringLiteral("Bluetooth controller error %1").arg(static_cast<int>(error)));
    });

    mService.reset(mController->addService(makeUartService()));
    if (!mService) {
        if (!mRetryTimer.isActive()) { // otherwise the controller has already told why
            onError(QStringLiteral("Could not add the UART service"));
        }
        return;
    }
    connect(mService.get(), &QLowEnergyService::descriptorWritten, this, &BlePeripheral::onDescriptorWritten);
    connect(mService.get(), &QLowEnergyService::characteristicChanged, this, &BlePeripheral::onCharacteristicChanged);

    // The 128-bit service UUID fills most of the 31-byte advertising packet,
    // so the name goes into the scan response.
    QLowEnergyAdvertisingData advertising;
    advertising.setDiscoverability(QLowEnergyAdvertisingData::DiscoverabilityGeneral);
    advertising.setServices({ kUartServiceUuid });

    QLowEnergyAdvertisingData scanResponse;
    scanResponse.setLocalName(mAdvertisedName);

    mController->startAdvertising(QLowEnergyAdvertisingParameters(), advertising, scanResponse);
    if (!mRetryTimer.isActive()) { // it may have failed right away
        emit advertisingStarted();
    }
}

void BlePeripheral::onError(const QString &message)
{
    emit errorOccurred(message);
    if (!mClientConnected) {
        mRetryTimer.start();
    }
}

void BlePeripheral::onConnected()
{
    if (mClientConnected) {
        return;
    }
    mClientConnected = true;
    mRetryTimer.stop();
    emit clientConnected();
    mSubscribeFallbackTimer.start();
}

void BlePeripheral::onDisconnected()
{
    mSubscribeFallbackTimer.stop();
    mClientConnected = false;
    mSubscribed = false;
    emit clientDisconnected();
    // A fresh controller is the reliable way to advertise again on all
    // backends (as in Qt's own peripheral examples). Deferred, since this
    // slot is called from inside the old controller.
    QTimer::singleShot(0, this, &BlePeripheral::setUpController);
}

void BlePeripheral::onDescriptorWritten(const QLowEnergyDescriptor &descriptor, const QByteArray &value)
{
    if (descriptor.type() != QBluetoothUuid::DescriptorType::ClientCharacteristicConfiguration) {
        return;
    }
    const bool notificationsOn = !value.isEmpty() && (static_cast<unsigned char>(value.at(0)) & 0x01);
    if (notificationsOn) {
        markSubscribed();
    } else {
        mSubscribed = false;
    }
}

void BlePeripheral::onCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &value)
{
    if (characteristic.uuid() != kRxCharacteristicUuid) {
        return;
    }
    mReceiveBuffer += value;
    qsizetype newlineIndex = mReceiveBuffer.indexOf('\n');
    while (newlineIndex >= 0) {
        const QByteArray line = mReceiveBuffer.left(newlineIndex).trimmed();
        mReceiveBuffer.remove(0, newlineIndex + 1);
        if (!line.isEmpty()) {
            emit lineReceived(QString::fromUtf8(line));
            // The app greets with HEARTBEAT after turning notifications on,
            // so any line from it means it is ready to receive.
            onConnected();
            markSubscribed();
        }
        newlineIndex = mReceiveBuffer.indexOf('\n');
    }
}

void BlePeripheral::markSubscribed()
{
    mSubscribeFallbackTimer.stop();
    if (mSubscribed || !mClientConnected) {
        return;
    }
    mSubscribed = true;
    emit clientSubscribed();
}

} // namespace dartomat::detection

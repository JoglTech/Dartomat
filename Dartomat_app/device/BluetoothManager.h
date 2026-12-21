#ifndef DARTOMAT_DEVICE_BLUETOOTHMANAGER_H
#define DARTOMAT_DEVICE_BLUETOOTHMANAGER_H

#include <QBluetoothDeviceDiscoveryAgent>
#include <QBluetoothDeviceInfo>
#include <QByteArray>
#include <QLowEnergyCharacteristic>
#include <QLowEnergyController>
#include <QLowEnergyService>
#include <QObject>
#include <QString>

#include "device/DeviceTransport.h"

namespace dartomat::device {

// BLE transport: scans for and connects to a device advertising the
// Dartomat UART service (Nordic UART Service UUIDs) and exchanges raw
// bytes with it. See DeviceTransport for the contract.
//
// connected() is emitted once the UART characteristics are discovered and
// notifications are enabled, not merely once the BLE link is up. Scan
// results are filtered by the UART service UUID (see the .cpp).
class BluetoothManager : public DeviceTransport
{
    Q_OBJECT

public:
    explicit BluetoothManager(QObject *parent = nullptr);
    ~BluetoothManager() override;

    void startScan() override;
    void stopScan() override;

    void connectToDevice(const QBluetoothDeviceInfo &device) override;
    void disconnectFromDevice() override;
    bool isConnected() const override;

    bool sendData(const QByteArray &data) override;

private slots:
    void onDeviceDiscovered(const QBluetoothDeviceInfo &device);
    void onDiscoveryErrorOccurred(QBluetoothDeviceDiscoveryAgent::Error error);

    void onControllerConnected();
    void onControllerDisconnected();
    void onControllerErrorOccurred(QLowEnergyController::Error error);
    void onServiceDiscoveryFinished();

    void onServiceStateChanged(QLowEnergyService::ServiceState state);
    void onCharacteristicChanged(const QLowEnergyCharacteristic &characteristic, const QByteArray &value);
    void onServiceErrorOccurred(QLowEnergyService::ServiceError error);

private:
    void startDiscovery();
    void failConnection(const QString &message);
    void resetConnectionState();

    QBluetoothDeviceDiscoveryAgent *mDiscoveryAgent;
    // Waiting for the user to answer the OS's Bluetooth permission prompt.
    bool mAskingPermission;
    QLowEnergyController *mController;
    QLowEnergyService *mUartService;
    QLowEnergyCharacteristic mWriteCharacteristic;
    QLowEnergyCharacteristic mNotifyCharacteristic;
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_BLUETOOTHMANAGER_H
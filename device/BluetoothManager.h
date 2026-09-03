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

namespace dartomat::device {

// Low-level BLE transport: scans for and connects to a device advertising
// the Dartomat UART service (Nordic UART Service UUIDs) and exchanges raw
// bytes with it. Knows nothing about the Dartomat wire protocol -- that's
// DeviceManager's job.
//
// Contract: any error this cannot recover from also results in a
// disconnected() emission, so callers only need to react to
// connected()/disconnected() to know whether the transport is usable.
class BluetoothManager : public QObject
{
    Q_OBJECT

public:
    explicit BluetoothManager(QObject *parent = nullptr);
    ~BluetoothManager() override;

    void startScan();
    void stopScan();

    void connectToDevice(const QBluetoothDeviceInfo &device);
    void disconnectFromDevice();
    bool isConnected() const;

    // Sends raw bytes to the device. Returns false if not connected/ready.
    bool sendData(const QByteArray &data);

signals:
    // Emitted once per matching device found during a scan (filtered by
    // the UART service UUID -- see the .cpp).
    void deviceFound(const QBluetoothDeviceInfo &device);
    void scanFinished();

    // Emitted once the UART characteristics are discovered and
    // notifications are enabled, not merely once the BLE link is up.
    void connected();
    void disconnected();

    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &message);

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
    void failConnection(const QString &message);
    void resetConnectionState();

    QBluetoothDeviceDiscoveryAgent *mDiscoveryAgent;
    QLowEnergyController *mController;
    QLowEnergyService *mUartService;
    QLowEnergyCharacteristic mWriteCharacteristic;
    QLowEnergyCharacteristic mNotifyCharacteristic;
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_BLUETOOTHMANAGER_H
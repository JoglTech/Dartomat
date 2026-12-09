#ifndef DARTOMAT_DEVICE_DEVICETRANSPORT_H
#define DARTOMAT_DEVICE_DEVICETRANSPORT_H

#include <QBluetoothDeviceInfo>
#include <QByteArray>
#include <QObject>
#include <QString>

namespace dartomat::device {

// A raw-bytes link to a scoring board: finding boards, connecting, and
// exchanging bytes. Knows nothing about the Dartomat wire protocol --
// that's DeviceManager's job. Implemented by BluetoothManager (real BLE
// boards) and SimulatedBoard (a virtual board for testing without
// hardware); DeviceManager treats both the same.
//
// Contract: any error a transport cannot recover from also results in a
// disconnected() emission, so callers only need to react to
// connected()/disconnected() to know whether the link is usable.
class DeviceTransport : public QObject
{
    Q_OBJECT

public:
    using QObject::QObject;
    ~DeviceTransport() override = default;

    virtual void startScan() = 0;
    virtual void stopScan() = 0;

    virtual void connectToDevice(const QBluetoothDeviceInfo &device) = 0;
    virtual void disconnectFromDevice() = 0;
    virtual bool isConnected() const = 0;

    // Sends raw bytes to the device. Returns false if not connected/ready.
    virtual bool sendData(const QByteArray &data) = 0;

signals:
    void deviceFound(const QBluetoothDeviceInfo &device);
    void scanFinished();

    // Emitted once the link is ready to exchange data.
    void connected();
    void disconnected();

    void dataReceived(const QByteArray &data);
    void errorOccurred(const QString &message);
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_DEVICETRANSPORT_H

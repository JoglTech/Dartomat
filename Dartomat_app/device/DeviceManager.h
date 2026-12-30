#ifndef DARTOMAT_DEVICE_DEVICEMANAGER_H
#define DARTOMAT_DEVICE_DEVICEMANAGER_H

#include <QBluetoothDeviceInfo>
#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QString>
#include <QTimer>
#include <string>

#include "core/game/Dart.h"
#include "protocol/DartomatProtocol.h"
#include "protocol/DeviceCapabilities.h"
#include "device/DeviceTransport.h"

namespace dartomat::device {

enum class DeviceConnectionState
{
    Disconnected,
    Connecting,
    Connected
};

// Bridges raw-bytes transports (BLE boards, the simulated board) with the
// Dartomat wire protocol (DartomatProtocol/DeviceMessage), exposing typed
// events to callers (app/controllers/DeviceController) and owning the
// reconnect-on-drop policy.
//
// Several transports can be registered; a scan runs on all of them, and
// connecting to a found device uses the transport that found it. Only one
// device is connected at a time.
class DeviceManager : public QObject
{
    Q_OBJECT

public:
    // Takes ownership of the transports. Must not be empty.
    explicit DeviceManager(const QList<DeviceTransport *> &transports, QObject *parent = nullptr);
    ~DeviceManager() override;

    void startScan();
    void stopScan();

    // Connects to the given device and enables automatic reconnect: if
    // the connection later drops unexpectedly, DeviceManager retries
    // against the same device until it succeeds or disconnectFromDevice()
    // is called explicitly.
    void connectToDevice(const QBluetoothDeviceInfo &device);
    void disconnectFromDevice();

    DeviceConnectionState getConnectionState() const;

    // The device currently connected/connecting (or last used), if any.
    const QBluetoothDeviceInfo &getCurrentDevice() const;

    // Sends a command to the connected device (CALIBRATE); false if none is
    // connected.
    bool sendMessage(const common::DeviceMessage &message);

    // Stable id for a device across scans: the BLE UUID on macOS/iOS
    // (which never expose MAC addresses), the address elsewhere.
    static QString deviceIdOf(const QBluetoothDeviceInfo &device);

    static constexpr int kReconnectIntervalMs = 3000;

signals:
    void deviceFound(const QBluetoothDeviceInfo &device);
    void scanFinished();
    // A transport failed, e.g. Bluetooth is off or not allowed.
    void transportError(const QString &message);

    void connectionStateChanged(dartomat::device::DeviceConnectionState state);

    // The scoring event: a raw hit reported by the device. Not yet
    // validated -- pass sector/ring through core::ScoringEngine::validate()
    // to get a trustworthy core::Dart before handing it to GameEngine.
    // distanceMm: from the board's centre, if the device knows it (else
    // negative) -- for deciding a bull-off.
    void hitReceived(int sector, dartomat::core::Ring ring, double distanceMm);

    // The darts were pulled out of the board (turn over).
    void takeoutReceived();

    void capabilitiesReceived(const dartomat::common::DeviceCapabilities &capabilities);
    void deviceErrorReceived(int code, const QString &message);

    // Lasts until the next one or until deviceReady().
    void deviceProblemReceived(int code, const QString &message);
    void deviceReady();

private:
    void onTransportConnected(DeviceTransport *transport);
    void onTransportDisconnected(DeviceTransport *transport);
    void onDataReceived(DeviceTransport *transport, const QByteArray &data);
    void onReconnectTimerTimeout();

    void setConnectionState(DeviceConnectionState state);
    void handleLine(const std::string &line);

    QList<DeviceTransport *> mTransports;
    DeviceTransport *mActiveTransport;
    QHash<QString, DeviceTransport *> mTransportByDeviceId;
    int mPendingScans;
    common::DartomatProtocol mProtocol;

    DeviceConnectionState mState;
    QByteArray mReceiveBuffer;

    QBluetoothDeviceInfo mLastDevice;
    bool mAutoReconnectEnabled;
    QTimer *mReconnectTimer;
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_DEVICEMANAGER_H
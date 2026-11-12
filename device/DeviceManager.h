#ifndef DARTOMAT_DEVICE_DEVICEMANAGER_H
#define DARTOMAT_DEVICE_DEVICEMANAGER_H

#include <QBluetoothDeviceInfo>
#include <QByteArray>
#include <QObject>
#include <QString>
#include <QTimer>
#include <string>

#include "core/game/Dart.h"
#include "core/protocol/DartomatProtocol.h"
#include "core/protocol/DeviceCapabilities.h"
#include "device/BluetoothManager.h"

namespace dartomat::device {

enum class DeviceConnectionState
{
    Disconnected,
    Connecting,
    Connected
};

// Bridges the raw-bytes BluetoothManager transport with the Dartomat wire
// protocol (DartomatProtocol/DeviceMessage), exposing typed events to
// callers (eventually app/controllers/DeviceController) and owning the
// reconnect-on-drop policy.
class DeviceManager : public QObject
{
    Q_OBJECT

public:
    explicit DeviceManager(QObject *parent = nullptr);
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

signals:
    void deviceFound(const QBluetoothDeviceInfo &device);
    void scanFinished();

    void connectionStateChanged(dartomat::device::DeviceConnectionState state);

    // The scoring event: a raw hit reported by the device. Not yet
    // validated -- pass sector/ring through core::ScoringEngine::validate()
    // to get a trustworthy core::Dart before handing it to GameEngine.
    void hitReceived(int sector, dartomat::core::Ring ring);

    // The darts were pulled out of the board (turn over).
    void takeoutReceived();

    void capabilitiesReceived(const dartomat::core::DeviceCapabilities &capabilities);
    void deviceErrorReceived(int code, const QString &message);

private slots:
    void onBluetoothConnected();
    void onBluetoothDisconnected();
    void onDataReceived(const QByteArray &data);
    void onReconnectTimerTimeout();

private:
    void setConnectionState(DeviceConnectionState state);
    void handleLine(const std::string &line);

    static constexpr int kReconnectIntervalMs = 3000;

    BluetoothManager mBluetoothManager;
    core::DartomatProtocol mProtocol;

    DeviceConnectionState mState;
    QByteArray mReceiveBuffer;

    QBluetoothDeviceInfo mLastDevice;
    bool mAutoReconnectEnabled;
    QTimer *mReconnectTimer;
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_DEVICEMANAGER_H
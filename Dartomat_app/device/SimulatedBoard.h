#ifndef DARTOMAT_DEVICE_SIMULATEDBOARD_H
#define DARTOMAT_DEVICE_SIMULATEDBOARD_H

#include <QDeadlineTimer>
#include <string>

#include "core/game/Dart.h"
#include "protocol/DartomatProtocol.h"
#include "device/DeviceTransport.h"

namespace dartomat::device {

// A virtual scoring board, for developing and testing without hardware.
// It shows up in scans as "Dartomat Simulator" (while enabled), connects
// like a real board, and speaks the real wire protocol: everything it
// "detects" is encoded with DartomatProtocol and delivered in small
// chunks the way BLE notifications arrive, so DeviceManager's line
// buffering, decoding and reconnect logic all run for real.
class SimulatedBoard : public DeviceTransport
{
    Q_OBJECT

public:
    explicit SimulatedBoard(QObject *parent = nullptr);
    ~SimulatedBoard() override;

    // The QBluetoothDeviceInfo the simulator advertises itself with.
    static QBluetoothDeviceInfo deviceInfo();
    static bool isSimulator(const QBluetoothDeviceInfo &device);

    // When disabled, scans don't find the simulator (it stays connectable
    // if already found, so a running connection isn't affected).
    void setEnabled(bool enabled);
    bool isEnabled() const;

    // DeviceTransport
    void startScan() override;
    void stopScan() override;
    void connectToDevice(const QBluetoothDeviceInfo &device) override;
    void disconnectFromDevice() override;
    bool isConnected() const override;
    bool sendData(const QByteArray &data) override;

    // --- Simulation: what the board "detects" -----------------------------

    void simulateHit(int sector, core::Ring ring);
    void simulateTakeout();
    void simulateError(int code, const std::string &message);
    void simulateProblem(int code, const std::string &message);
    void simulateReady();

    // Drops the link as if the board went out of range. Connection
    // attempts fail until `unreachableMs` have passed.
    void simulateConnectionLoss(int unreachableMs = 0);

    // Sends raw bytes as-is (no encoding, no chunking) -- for tests of
    // garbled or oddly split data.
    void sendRaw(const QByteArray &bytes);

    static constexpr int kConnectDelayMs = 300;
    static constexpr int kChunkSize = 20; // default BLE notification payload

private:
    void sendLine(const std::string &line);

    common::DartomatProtocol mProtocol;
    bool mEnabled;
    bool mConnected;
    bool mConnecting;
    QDeadlineTimer mUnreachableUntil;
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_SIMULATEDBOARD_H

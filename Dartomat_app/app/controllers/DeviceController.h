#ifndef DARTOMAT_APP_CONTROLLERS_DEVICECONTROLLER_H
#define DARTOMAT_APP_CONTROLLERS_DEVICECONTROLLER_H

#include <QBluetoothDeviceInfo>
#include <QList>
#include <QObject>
#include <QString>
#include <QVariantList>
#include <QtQmlIntegration/qqmlintegration.h>

#include "device/DeviceManager.h"
#include "device/SimulatedBoard.h"
#ifdef DARTOMAT_WITH_LOCAL_DETECTION
#include "device/LocalDetection.h"
#endif

class QQmlEngine;
class QJSEngine;

namespace dartomat::app {

class SettingsController;

// Bridges QML to device/DeviceManager: scanning, connecting, connection
// state and device info. Incoming hits are re-emitted as hitReceived()
// with plain ints; main.cpp connects that straight to
// GameController::recordHit(), so QML never has to forward hits itself.
//
// Auto-connect: if enabled in SettingsController, a scan is started on
// launch and the board last connected to is reconnected as soon as the
// scan finds it.
//
// Exposed to QML as the `DeviceController` singleton.
class DeviceController : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(ConnectionState connectionState READ getConnectionState NOTIFY connectionStateChanged)
    Q_PROPERTY(bool scanning READ isScanning NOTIFY scanningChanged)

    // Found devices, each a map { id, name }. Pass the index into
    // connectToDevice().
    Q_PROPERTY(QVariantList devices READ getDevices NOTIFY devicesChanged)

    // Info about the connected device; empty / -1 until it has sent its
    // CAPABILITIES handshake.
    Q_PROPERTY(QString deviceName READ getDeviceName NOTIFY deviceInfoChanged)
    Q_PROPERTY(QString boardModel READ getBoardModel NOTIFY deviceInfoChanged)
    Q_PROPERTY(QString firmwareVersion READ getFirmwareVersion NOTIFY deviceInfoChanged)
    Q_PROPERTY(int batteryPercent READ getBatteryPercent NOTIFY deviceInfoChanged)

    Q_PROPERTY(QString lastError READ getLastError NOTIFY lastErrorChanged)

    // What keeps the connected board from detecting darts at the moment, e.g.
    // no light; empty if nothing does.
    Q_PROPERTY(QString boardProblem READ getBoardProblem NOTIFY boardProblemChanged)

    // Connected to the simulated board (SettingsController.boardSimulatorEnabled):
    // the game page then routes manual input through simulate*() instead.
    Q_PROPERTY(bool simulatorConnected READ isSimulatorConnected NOTIFY connectionStateChanged)

    // All-in-one mode: the app can run the detection with cameras on this
    // computer (built with DARTOMAT_WITH_LOCAL_DETECTION). The cameras
    // found by findLocalCameras(), each a map { id, name, missing }; the ones
    // to use are SettingsController.localCameraIds. After a search, chosen
    // cameras that weren't found are listed too (missing: true), so they can
    // be unticked -- otherwise they are used without being shown.
    // canRecalibrate: connected to cameras that can be told to calibrate
    // anew (recalibrateCameras()) -- the Pi or the ones on this computer,
    // not the simulator.
    Q_PROPERTY(bool canRecalibrate READ canRecalibrate NOTIFY connectionStateChanged)
    Q_PROPERTY(bool localDetectionSupported READ isLocalDetectionSupported CONSTANT)
    Q_PROPERTY(QVariantList localCameras READ getLocalCameras NOTIFY localCamerasChanged)
    Q_PROPERTY(bool findingLocalCameras READ isFindingLocalCameras NOTIFY localCamerasChanged)

public:
    // Mirrors device::DeviceConnectionState for QML.
    enum class ConnectionState
    {
        Disconnected = static_cast<int>(device::DeviceConnectionState::Disconnected),
        Connecting = static_cast<int>(device::DeviceConnectionState::Connecting),
        Connected = static_cast<int>(device::DeviceConnectionState::Connected)
    };
    Q_ENUM(ConnectionState)

    DeviceController(SettingsController *settings, QObject *parent = nullptr);
    ~DeviceController() override;

    static void setInstance(DeviceController *instance);
    static DeviceController *create(QQmlEngine *qmlEngine, QJSEngine *jsEngine);

    ConnectionState getConnectionState() const;
    bool isScanning() const;
    QVariantList getDevices() const;
    QString getDeviceName() const;
    QString getBoardModel() const;
    QString getFirmwareVersion() const;
    int getBatteryPercent() const;
    QString getLastError() const;
    QString getBoardProblem() const;
    bool isSimulatorConnected() const;
    bool isLocalDetectionSupported() const;
    QVariantList getLocalCameras() const;
    bool isFindingLocalCameras() const;
    bool canRecalibrate() const;

    // Call once after construction (main.cpp does): starts a scan if
    // auto-connect is on and a previous device is remembered.
    void startAutoConnect();

    Q_INVOKABLE void startScan();
    Q_INVOKABLE void stopScan();
    Q_INVOKABLE void connectToDevice(int deviceIndex);
    Q_INVOKABLE void disconnectFromDevice();

    // Simulated board only (no-ops otherwise): what the board "detects".
    // `ring` is a GameController.Ring value.
    Q_INVOKABLE void simulateHit(int sector, int ring);
    Q_INVOKABLE void simulateTakeout();
    // Board goes out of range for `unreachableMs`; auto-reconnect follows.
    Q_INVOKABLE void simulateConnectionLoss(int unreachableMs);

    // Looks for cameras on this computer in the background; fills
    // localCameras. On macOS and Windows it opens each one briefly.
    Q_INVOKABLE void findLocalCameras();
    // Forgets the cameras' calibration and makes a new one; the detection
    // starts afresh too (what the board looks like then is the empty board).
    // A Pi needs a detection that knows CALIBRATE (from 2026-12-30).
    Q_INVOKABLE void recalibrateCameras();

signals:
    void connectionStateChanged();
    void scanningChanged();
    void devicesChanged();
    void deviceInfoChanged();
    void lastErrorChanged();
    void boardProblemChanged();
    void localCamerasChanged();

    // Raw, not-yet-validated hit from the board. `ring` is a
    // core::Ring value (GameController::Ring in QML).
    void hitReceived(int sector, int ring, double distanceMm);

    void deviceErrorReceived(int code, const QString &message);

    // The darts were pulled out of the board. main.cpp connects this to
    // GameController::handleBoardTakeout().
    void takeoutReceived();

private slots:
    void onDeviceFound(const QBluetoothDeviceInfo &device);
    void onScanFinished();
    void onConnectionStateChanged(dartomat::device::DeviceConnectionState state);
    void onHitReceived(int sector, dartomat::core::Ring ring, double distanceMm);
    void onCapabilitiesReceived(const dartomat::common::DeviceCapabilities &capabilities);
    void onDeviceErrorReceived(int code, const QString &message);

private:
    void setScanning(bool scanning);
    void setLastError(const QString &error);
    void setBoardProblem(const QString &problem);
    void connectTo(const QBluetoothDeviceInfo &device);
    void applyLocalDetectionSettings();

    device::SimulatedBoard *mSimulator; // owned by mDeviceManager
#ifdef DARTOMAT_WITH_LOCAL_DETECTION
    device::LocalDetection *mLocalDetection; // likewise
#endif
    device::DeviceManager mDeviceManager;
    SettingsController *mSettings;

    bool mScanning;
    bool mAutoConnectPending;
    QList<QBluetoothDeviceInfo> mDevices;

    QString mDeviceName;
    QString mBoardModel;
    QString mFirmwareVersion;
    int mBatteryPercent;
    QString mLastError;
    QString mBoardProblem;
    QVariantList mLocalCameras;
    bool mLocalCamerasSearched = false;
    bool mFindingLocalCameras;

    static DeviceController *sInstance;
};

} // namespace dartomat::app

#endif // DARTOMAT_APP_CONTROLLERS_DEVICECONTROLLER_H

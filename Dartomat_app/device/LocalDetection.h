#ifndef DARTOMAT_DEVICE_LOCALDETECTION_H
#define DARTOMAT_DEVICE_LOCALDETECTION_H

#include <memory>

#include <QBluetoothDeviceInfo>
#include <QList>
#include <QString>
#include <QStringList>

#include "device/DeviceTransport.h"
#include "protocol/DartomatProtocol.h"

namespace dartomat::detection {
class DartDetector;
class Logger;
} // namespace dartomat::detection

namespace dartomat::device {

// The dart detection running inside the app, with cameras on this computer
// (all-in-one mode, Mac/Windows/Linux; only built with
// DARTOMAT_WITH_LOCAL_DETECTION). To the rest of the app it is one more
// board: it shows up in scans as "Cameras (local)", and what the detection
// reports arrives as protocol lines, exactly as from the Pi.
//
// Instead of cameras it can replay a recording made with the detection's
// record tool -- for trying the app without a board.
class LocalDetection : public DeviceTransport
{
    Q_OBJECT

public:
    struct Camera
    {
        QString id; // Linux: the USB port's /dev/v4l/by-path link; else the camera's number
        QString name; // for the user
    };

    explicit LocalDetection(QObject *parent = nullptr);
    ~LocalDetection() override;

    static QBluetoothDeviceInfo deviceInfo();
    static bool isLocalDetection(const QBluetoothDeviceInfo &device);

    // The cameras to use (Camera::id). Takes effect at the next connect.
    void setCameras(const QStringList &cameraIds);
    // If set, the recording in this folder is played instead of using the
    // cameras. Takes effect at the next connect.
    void setReplayFolder(const QString &folder);
    // Switched off, scans don't find it. Takes effect at the next scan.
    void setEnabled(bool enabled);
    // Where the log and the pictures of unclear darts go.
    void setDataFolder(const QString &folder);

    // Scans find it once there is something to run: two cameras or a
    // recording.
    bool isAvailable() const;

    // The cameras connected to this computer. Opens each one briefly on
    // macOS and Windows, so it takes a moment -- call it off the GUI thread.
    static QList<Camera> findCameras();
    // How a chosen camera (Camera::id) is called in messages ("Camera ...
    // not available"), matching the names of findCameras(): "/dev/video2",
    // on Linux "USB 0:2:1.0" if it isn't plugged in; "2" for "Camera 2".
    static QString describeCamera(const QString &id);

    // Calibrates all cameras anew, if running.
    void recalibrate();

    // DeviceTransport
    void startScan() override;
    void stopScan() override;
    void connectToDevice(const QBluetoothDeviceInfo &device) override;
    void disconnectFromDevice() override;
    bool isConnected() const override;
    bool sendData(const QByteArray &data) override;

    // At least this many cameras are needed for positions.
    static constexpr int kMinCameras = 2;

private:
    void start();
    void stop();
    void sendLine(const std::string &line);

    QStringList mCameraIds;
    QString mReplayFolder;
    bool mEnabled = false;
    QString mDataFolder;
    common::DartomatProtocol mProtocol;
    std::unique_ptr<detection::Logger> mLogger;
    std::unique_ptr<detection::DartDetector> mDetector;
    bool mConnected;
    bool mAskingPermission;
    // Counts the connections, so lines the detection queued just before a
    // disconnect don't arrive in the next one.
    int mSession;
};

} // namespace dartomat::device

#endif // DARTOMAT_DEVICE_LOCALDETECTION_H

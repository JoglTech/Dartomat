#include "device/LocalDetection.h"

#include <filesystem>
#include <utility>
#include <vector>

#include <QBluetoothUuid>
#include <QCoreApplication>
#include <QDir>
#include <QPermissions>
#include <QTimer>

#include <opencv2/videoio.hpp>

#include "config/DetectorConfig.h"
#include "logging/Logger.h"
#include "protocol/DeviceCapabilities.h"
#include "protocol/DeviceMessage.h"
#include "recording/Recording.h"
#include "vision/CameraDiscovery.h"
#include "vision/DartDetector.h"
#include "vision/LiveCamera.h"

namespace dartomat::device {

namespace {

const QBluetoothUuid kLocalDetectionUuid(QStringLiteral("{d4a7c0de-5157-4b0a-9d00-000000000002}"));

// Camera numbers tried by findCameras() on macOS and Windows.
constexpr int kMaxCameraNumbers = 8;

common::DeviceCapabilities makeCapabilities(bool replaying)
{
    // Fields are separated by spaces, so they can't contain any.
    common::DeviceCapabilities capabilities;
    capabilities.deviceId = "DARTOMAT-LOCAL";
    capabilities.firmwareVersion = "app";
    capabilities.protocolVersion = "1";
    capabilities.boardModel = replaying ? "Dartomat-Recording" : "Dartomat-Cameras";
    capabilities.batteryPercent = 100;
    capabilities.supportedRings = { common::Ring::Miss, common::Ring::Single, common::Ring::Double,
                                    common::Ring::Treble, common::Ring::OuterBull, common::Ring::InnerBull };
    return capabilities;
}

} // namespace

LocalDetection::LocalDetection(QObject *parent)
    : DeviceTransport(parent)
    , mConnected(false)
    , mAskingPermission(false)
    , mSession(0)
{
}

LocalDetection::~LocalDetection()
{
    stop();
}

QBluetoothDeviceInfo LocalDetection::deviceInfo()
{
    QBluetoothDeviceInfo info(kLocalDetectionUuid, QStringLiteral("Cameras (local)"), 0);
    info.setCoreConfigurations(QBluetoothDeviceInfo::LowEnergyCoreConfiguration);
    return info;
}

bool LocalDetection::isLocalDetection(const QBluetoothDeviceInfo &device)
{
    return device.deviceUuid() == kLocalDetectionUuid;
}

void LocalDetection::setCameras(const QStringList &cameraIds)
{
    mCameraIds = cameraIds;
}

void LocalDetection::setReplayFolder(const QString &folder)
{
    mReplayFolder = folder;
}

void LocalDetection::setDataFolder(const QString &folder)
{
    mDataFolder = folder;
}

void LocalDetection::setEnabled(bool enabled)
{
    mEnabled = enabled;
}

bool LocalDetection::isAvailable() const
{
    return mEnabled && (!mReplayFolder.isEmpty() || mCameraIds.size() >= kMinCameras);
}

QList<LocalDetection::Camera> LocalDetection::findCameras()
{
    QList<Camera> cameras;
#ifdef __linux__
    for (const detection::DiscoveredCamera &camera : detection::discoverCameras()) {
        cameras.append({ QString::fromStdString(camera.path), QString::fromStdString(camera.device) });
    }
#else
    // No list of the cameras to be had through OpenCV: try the numbers.
    for (int number = 0; number < kMaxCameraNumbers; ++number) {
        cv::VideoCapture camera(number, cv::CAP_ANY);
        if (!camera.isOpened()) {
            break; // they are numbered without gaps
        }
        const int width = static_cast<int>(camera.get(cv::CAP_PROP_FRAME_WIDTH));
        const int height = static_cast<int>(camera.get(cv::CAP_PROP_FRAME_HEIGHT));
        cameras.append({ QString::number(number),
                         QCoreApplication::translate("LocalDetection", "Camera %1 (%2×%3)")
                             .arg(number + 1)
                             .arg(width)
                             .arg(height) });
    }
#endif
    return cameras;
}

QString LocalDetection::describeCamera(const QString &id)
{
#ifdef __linux__
    std::error_code error;
    const std::filesystem::path device = std::filesystem::canonical(id.toStdString(), error);
    if (!error) {
        return QString::fromStdString(device.string());
    }
    // A /dev/v4l/by-path link of a USB port, e.g.
    // ".../pci-0000:00:14.0-usb-0:2:1.0-video-index0": the port is what tells it.
    const qsizetype usb = id.lastIndexOf(QStringLiteral("usb-"));
    if (usb >= 0) {
        QString port = id.mid(usb + 4);
        port.remove(QStringLiteral("-video-index0"));
        return QCoreApplication::translate("LocalDetection", "USB %1").arg(port);
    }
    return id;
#else
    bool isNumber = false;
    const int number = id.toInt(&isNumber);
    return isNumber ? QString::number(number + 1) : id; // the list's "Camera 2 (1920×1080)"
#endif
}

void LocalDetection::recalibrate()
{
    if (mDetector) {
        mDetector->recalibrate();
    }
}

void LocalDetection::startScan()
{
    // Asynchronous like a real scan, so callers see the same signal order.
    QTimer::singleShot(0, this, [this] {
        if (isAvailable()) {
            emit deviceFound(deviceInfo());
        }
        emit scanFinished();
    });
}

void LocalDetection::stopScan()
{
}

void LocalDetection::connectToDevice(const QBluetoothDeviceInfo &device)
{
    if (!isLocalDetection(device) || mConnected || mAskingPermission) {
        return;
    }
    if (!mReplayFolder.isEmpty()) {
        QTimer::singleShot(0, this, [this] { start(); });
        return;
    }

    // macOS asks the user before an app may use a camera.
    const QCameraPermission permission;
    switch (qApp->checkPermission(permission)) {
    case Qt::PermissionStatus::Granted:
        QTimer::singleShot(0, this, [this] { start(); });
        return;
    case Qt::PermissionStatus::Undetermined:
        mAskingPermission = true;
        qApp->requestPermission(permission, this, [this](const QPermission &answer) {
            mAskingPermission = false;
            if (answer.status() == Qt::PermissionStatus::Granted) {
                start();
            } else {
                emit errorOccurred(QStringLiteral("Camera permission denied"));
                emit disconnected();
            }
        });
        return;
    case Qt::PermissionStatus::Denied:
        QTimer::singleShot(0, this, [this] {
            emit errorOccurred(QStringLiteral("Camera permission denied -- allow it in the system settings"));
            emit disconnected();
        });
        return;
    }
}

void LocalDetection::start()
{
    if (mConnected) {
        return;
    }
    const bool replaying = !mReplayFolder.isEmpty();
    const std::filesystem::path dataFolder = QDir(mDataFolder).filesystemAbsolutePath();

    auto logger = std::make_unique<detection::Logger>(detection::LogLevel::Info, false);
    if (!mDataFolder.isEmpty()) {
        logger->openFile(dataFolder / "detection.log");
    }

    std::vector<std::unique_ptr<detection::CameraSource>> cameras;
    if (replaying) {
        detection::Recording recording;
        std::string error;
        if (!detection::loadRecording(QDir(mReplayFolder).filesystemAbsolutePath(), recording, error)) {
            emit errorOccurred(QStringLiteral("Cannot play the recording: %1").arg(QString::fromStdString(error)));
            emit disconnected();
            return;
        }
        logger->info("Replaying " + recording.folder.string());
        cameras = detection::createReplayCameras(recording, detection::ReplaySpeed::RealTime);
    } else {
        detection::DetectorConfig config;
        for (const QString &id : std::as_const(mCameraIds)) {
            // Named as in the settings' list: "cam1" for the first chosen
            // camera read like the computer's first one (its own front camera).
            config.cameras.push_back({ describeCamera(id).toStdString(), id.toStdString(), true });
        }
        logger->info("Using " + std::to_string(config.cameras.size()) + " cameras");
        cameras = detection::createLiveCameras(config, *logger);
    }
    if (cameras.size() < static_cast<std::size_t>(kMinCameras)) {
        emit errorOccurred(QStringLiteral("At least %1 cameras are needed").arg(kMinCameras));
        emit disconnected();
        return;
    }

    mLogger = std::move(logger);
    mDetector = std::make_unique<detection::DartDetector>(std::move(cameras), *mLogger);
    const int session = ++mSession;
    // Called from the detection's threads; the lines go out in the GUI thread.
    mDetector->setMessageHandler([this, session](const common::DeviceMessage &message) {
        const std::string line = common::DartomatProtocol().encode(message);
        QMetaObject::invokeMethod(
            this,
            [this, session, line] {
                if (mConnected && session == mSession) {
                    sendLine(line);
                }
            },
            Qt::QueuedConnection);
    });
    if (!mDataFolder.isEmpty()) {
        mDetector->setDiagnosticsFolder(dataFolder / "unclear");
    }

    mConnected = true;
    emit connected();
    // The handshake every board sends right after connecting; the
    // detection's own messages (PROBLEM while it calibrates, ...) follow.
    sendLine(mProtocol.encode(common::DeviceMessage::capabilities(makeCapabilities(replaying))));

    // Cameras that aren't there yet are added as soon as they are.
    const auto missingCameras =
        replaying ? detection::DartDetector::MissingCameras::Fail : detection::DartDetector::MissingCameras::WaitFor;
    if (!mDetector->start(missingCameras)) {
        stop();
        emit errorOccurred(QStringLiteral("The recording can't be played"));
        emit disconnected();
    }
}

void LocalDetection::stop()
{
    ++mSession;
    mConnected = false;
    if (mDetector) {
        mDetector->stop(); // waits for its threads
        mDetector.reset();
    }
    mLogger.reset();
}

void LocalDetection::disconnectFromDevice()
{
    if (!mConnected) {
        return;
    }
    stop();
    emit disconnected();
}

bool LocalDetection::isConnected() const
{
    return mConnected;
}

bool LocalDetection::sendData(const QByteArray &data)
{
    // Like the Pi: CALIBRATE is acted on, the heartbeat ignored.
    for (const QByteArray &line : data.split('\n')) {
        const auto message = mProtocol.decode(line.trimmed().toStdString());
        if (message && message->getType() == common::DeviceMessageType::Calibrate) {
            recalibrate();
        }
    }
    return mConnected;
}

void LocalDetection::sendLine(const std::string &line)
{
    emit dataReceived(QByteArray::fromStdString(line) + '\n');
}

} // namespace dartomat::device

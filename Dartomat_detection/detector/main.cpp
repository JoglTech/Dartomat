// dartomat-detector -- the detection as a program for the Raspberry Pi.
//
//   dartomat-detector --init-config      find the cameras, write a configuration
//   dartomat-detector --check            run the cameras briefly, calibrate, report
//   dartomat-detector                    run until Ctrl+C / SIGTERM
//   dartomat-detector --replay <folder>  use a recording instead of cameras
//
// While running, the app finds it over Bluetooth like a scoring board;
// --no-bluetooth only logs what the app would get.

#include <cmath>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <vector>

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QFile>
#include <QStandardPaths>
#include <QTimer>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>

#include "bluetooth/AppLink.h"
#include "bluetooth/BlePeripheral.h"
#include "calibration/BoardOverlay.h"
#include "config/ConfigFile.h"
#include "host/HostSupport.h"
#include "logging/Logger.h"
#include "protocol/DartomatProtocol.h"
#include "recording/Recording.h"
#include "vision/CameraDiscovery.h"
#include "vision/DartDetector.h"
#include "vision/LiveCamera.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

constexpr int kCheckDurationMs = 5000;
constexpr int kCalibrationTimeoutMs = 15000; // from the start of the check
constexpr int kFinishedCheckIntervalMs = 100;
constexpr int kStatusIntervalMs = 10 * 60 * 1000;
// Slower than this share of the configured frame rate fails the check.
constexpr double kMinFrameRateShare = 0.9;

QString dataFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + QStringLiteral("/dartomat");
}

QString defaultLogPath()
{
    return dataFolder() + QStringLiteral("/detector.log");
}

common::DeviceCapabilities makeCapabilities()
{
    // Fields are separated by spaces, so they can't contain any.
    common::DeviceCapabilities capabilities;
    capabilities.deviceId = "DARTOMAT-DETECTOR";
    capabilities.firmwareVersion = DARTOMAT_DETECTION_VERSION;
    capabilities.protocolVersion = "1";
    capabilities.boardModel = "Dartomat-Cameras";
    capabilities.batteryPercent = 100; // plugged in
    capabilities.supportedRings = { common::Ring::Miss, common::Ring::Single, common::Ring::Double,
                                    common::Ring::Treble, common::Ring::OuterBull, common::Ring::InnerBull };
    return capabilities;
}

int initConfig(const QString &path)
{
    if (QFile::exists(path)) {
        std::cerr << path.toStdString() << " already exists. Delete it first to start over.\n";
        return kExitConfigProblem;
    }

    DetectorConfig config;
    for (const DiscoveredCamera &camera : discoverCameras()) {
        const std::string name = "cam" + std::to_string(config.cameras.size() + 1);
        config.cameras.push_back({ name, camera.path, true });
        std::cout << name << ": " << camera.device << " at " << camera.path << "\n";
    }
    const auto problems = validate(config);
    if (!problems.empty()) {
        for (const std::string &problem : problems) {
            std::cerr << "Error: " << problem << "\n";
        }
        return kExitCameraProblem;
    }

    std::string error;
    if (!saveConfig(config, path, &error)) {
        std::cerr << "Cannot write " << path.toStdString() << ": " << error << "\n";
        return kExitConfigProblem;
    }
    std::cout << "Configuration written to " << path.toStdString() << "\n";
    return kExitOk;
}

// Logs what each camera delivered; returns whether it's as configured.
bool reportCameras(const CameraGroup &cameras, const CaptureConfig &expected, Logger &logger)
{
    bool allGood = true;
    for (std::size_t i = 0; i < cameras.getCameraCount(); ++i) {
        const CameraStats stats = cameras.getStats(i);
        const cv::Mat picture = decodeFrame(cameras.getLatestFrame(i));
        const std::string name = "Camera \"" + cameras.getCameraName(i) + "\": ";
        if (picture.empty()) {
            logger.error(name + "no usable picture");
            allGood = false;
            continue;
        }

        const cv::Scalar mean = cv::mean(picture);
        std::ostringstream text;
        text << std::fixed << std::setprecision(1) << name << picture.cols << "x" << picture.rows << ", "
             << stats.getFramesPerSecond() << " fps, " << stats.frames << " frames, "
             << static_cast<double>(stats.bytes) / static_cast<double>(stats.frames) / 1024.0 << " KB each, brightness "
             << std::setprecision(0) << (mean[0] + mean[1] + mean[2]) / 3.0 << " of 255";

        const bool good = picture.cols == expected.width && picture.rows == expected.height
            && stats.getFramesPerSecond() >= kMinFrameRateShare * expected.framesPerSecond;
        if (good) {
            logger.info(text.str());
        } else {
            std::ostringstream wanted;
            wanted << " -- expected " << expected.width << "x" << expected.height << " at "
                   << expected.framesPerSecond << " fps";
            logger.error(text.str() + wanted.str());
            allGood = false;
        }
    }
    return allGood;
}

// Saves a picture per camera with the board drawn where the calibration has
// it; returns whether all cameras are calibrated.
bool reportCalibration(const DartDetector &detector, const std::filesystem::path &folder, Logger &logger)
{
    std::error_code ignored; // writing the pictures fails then, too
    std::filesystem::create_directories(folder, ignored);
    bool allGood = true;
    const CameraGroup &cameras = detector.getCameras();
    for (std::size_t i = 0; i < cameras.getCameraCount(); ++i) {
        const std::string name = cameras.getCameraName(i);
        const auto calibration = detector.getCalibration(i);
        const cv::Mat picture = decodeFrame(cameras.getLatestFrame(i));
        if (!calibration || picture.empty()) {
            logger.error("Camera \"" + name + "\": not calibrated");
            allGood = false;
            continue;
        }
        const std::string file = (folder / ("calibration-" + name + ".jpg")).string();
        bool written = false;
        try {
            written = cv::imwrite(file, drawBoardOverlay(picture, calibration->model));
        } catch (const cv::Exception &) {
        }
        if (written) {
            logger.info("Control picture: " + file);
        } else {
            logger.warning("Cannot write " + file);
        }
    }
    return allGood;
}

// One line for the log every now and then: does everything still work?
class StatusReport
{
public:
    StatusReport(const DartDetector &detector, const AppLink *link, Logger &logger)
        : mDetector(detector)
        , mLink(link)
        , mLogger(logger)
        , mFrames(detector.getCameras().getCameraCount(), 0)
    {
        mElapsed.start();
    }

    void write()
    {
        const double seconds = static_cast<double>(mElapsed.restart()) / 1000.0;
        std::ostringstream text;
        text << std::fixed << std::setprecision(1) << "Status: ";
        const CameraGroup &cameras = mDetector.getCameras();
        for (std::size_t i = 0; i < cameras.getCameraCount(); ++i) {
            const std::uint64_t frames = cameras.getStats(i).frames;
            text << cameras.getCameraName(i) << " " << static_cast<double>(frames - mFrames[i]) / seconds << " fps"
                 << (mDetector.getCalibration(i) ? "" : " not calibrated") << ", ";
            mFrames[i] = frames;
        }
        if (mLink) {
            text << (mLink->isAppConnected() ? "app connected, " : "no app, ");
        }
        const auto problem = mDetector.getProblem();
        text << (problem ? "problem: " + problem->getErrorMessage() : "no problem");
        mLogger.info(text.str());
    }

private:
    const DartDetector &mDetector;
    const AppLink *mLink;
    Logger &mLogger;
    std::vector<std::uint64_t> mFrames; // per camera, at the last report
    QElapsedTimer mElapsed;
};

} // namespace

int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
    // Use BlueZ's D-Bus peripheral API (no root/CAP_NET_ADMIN needed), also
    // where it isn't Qt's default.
    qputenv("QT_BLUETOOTH_USE_DBUS_PERIPHERAL", "1");
#endif
    QCoreApplication app(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Dartomat dart detection"));
    parser.addHelpOption();
    const QCommandLineOption configOption({ QStringLiteral("c"), QStringLiteral("config") },
                                          QStringLiteral("Configuration file (default: %1).").arg(defaultConfigPath()),
                                          QStringLiteral("file"), defaultConfigPath());
    const QCommandLineOption initOption(QStringLiteral("init-config"),
                                        QStringLiteral("Find the connected cameras and write a new configuration."));
    const QCommandLineOption checkOption(QStringLiteral("check"),
                                         QStringLiteral("Run the cameras briefly, calibrate, report, then exit."));
    const QCommandLineOption picturesOption(QStringLiteral("pictures"),
                                            QStringLiteral("Where --check saves its control pictures (default: %1).")
                                                .arg(dataFolder()),
                                            QStringLiteral("folder"), dataFolder());
    const QCommandLineOption replayOption(QStringLiteral("replay"),
                                          QStringLiteral("Use a recording instead of the cameras. No configuration "
                                                         "needed. With --check at full speed."),
                                          QStringLiteral("folder"));
    const QCommandLineOption noBluetoothOption(QStringLiteral("no-bluetooth"),
                                               QStringLiteral("Only log the messages, don't offer them to the app."));
    parser.addOptions({ configOption, initOption, checkOption, picturesOption, replayOption, noBluetoothOption });
    parser.process(app);

    const QString configPath = parser.value(configOption);
    if (parser.isSet(initOption)) {
        return initConfig(configPath);
    }
    const bool checking = parser.isSet(checkOption);
    const bool replaying = parser.isSet(replayOption);

    Logger logger;
    CaptureConfig capture;
    QString boardName = QString::fromStdString(DetectorConfig().boardName);
    std::vector<std::unique_ptr<CameraSource>> cameras;
    if (replaying) {
        Recording recording;
        std::string error;
        if (!loadRecording(parser.value(replayOption).toStdString(), recording, error)) {
            logger.error("Cannot replay: " + error);
            return kExitCameraProblem;
        }
        logger.info("Replaying " + recording.folder.string() + ", " + std::to_string(recording.darts.size())
                    + " noted darts and takeouts");
        capture = recording.capture;
        cameras = createReplayCameras(recording, checking ? ReplaySpeed::AsFastAsPossible : ReplaySpeed::RealTime);
    } else {
        const auto config = loadConfigOrLog(configPath, logger);
        if (!config) {
            return kExitConfigProblem;
        }
        logger.setLevel(config->logging.level);
        const std::string logPath =
            config->logging.file.empty() ? defaultLogPath().toStdString() : config->logging.file;
        if (!logger.openFile(logPath)) {
            logger.warning("Cannot write the log file " + logPath + ", logging to the console only");
        }
        logger.info("dartomat-detector " DARTOMAT_DETECTION_VERSION ", configuration " + configPath.toStdString());
        capture = config->capture;
        boardName = QString::fromStdString(config->boardName);
        cameras = createLiveCameras(*config, logger);
    }

    const common::DartomatProtocol protocol;
    std::unique_ptr<AppLink> link; // outlives the detector, whose threads use it
    DartDetector detector(std::move(cameras), logger);
    if (!checking && !parser.isSet(noBluetoothOption)) {
        link = std::make_unique<AppLink>(std::make_unique<BlePeripheral>(boardName), makeCapabilities(), logger);
        link->setProblemSource([&detector] { return detector.getProblem(); });
        link->setCommandHandler([&detector](const common::DeviceMessage &command) {
            if (command.getType() == common::DeviceMessageType::Calibrate) {
                detector.recalibrate();
            }
        });
    }
    detector.setMessageHandler([&link, &logger, &protocol](const common::DeviceMessage &message) {
        if (link) {
            link->sendMessage(message);
        } else {
            logger.info("-> " + protocol.encode(message));
        }
    });
    detector.setDiagnosticsFolder((dataFolder() + QStringLiteral("/unclear")).toStdString());
    // After switching on the Pi the cameras may take a moment.
    if (!detector.start(checking ? DartDetector::MissingCameras::Fail : DartDetector::MissingCameras::WaitFor)) {
        return kExitCameraProblem;
    }
    if (link) {
        logger.info("Bluetooth name: \"" + boardName.toStdString() + "\"");
        link->start();
    }

    quitOnSignal(app);
    QTimer finishedTimer;
    QElapsedTimer elapsed;
    elapsed.start();
    QObject::connect(&finishedTimer, &QTimer::timeout, &app, [&detector, &elapsed, checking, replaying] {
        const bool finished = detector.getCameras().isFinished();
        if (!checking) {
            if (finished) {
                QCoreApplication::quit();
            }
            return;
        }
        const bool seenEnough = replaying ? finished : elapsed.hasExpired(kCheckDurationMs);
        if (seenEnough && (detector.isCalibrated() || elapsed.hasExpired(kCalibrationTimeoutMs))) {
            QCoreApplication::quit();
        }
    });
    finishedTimer.start(kFinishedCheckIntervalMs);
    if (checking && !replaying) {
        logger.info("Checking the cameras for " + std::to_string(kCheckDurationMs / 1000) + " seconds");
    } else if (!checking) {
        logger.info("Running, stop with Ctrl+C");
    }
    StatusReport status(detector, link.get(), logger);
    QTimer statusTimer;
    QObject::connect(&statusTimer, &QTimer::timeout, &app, [&status] { status.write(); });
    if (!checking) {
        statusTimer.start(kStatusIntervalMs);
    }

    const int exitCode = app.exec();
    detector.stop();
    bool allGood = reportCameras(detector.getCameras(), capture, logger);
    if (checking) {
        allGood = reportCalibration(detector, parser.value(picturesOption).toStdString(), logger) && allGood;
        if (allGood) {
            logger.info("Check passed");
        } else {
            logger.error("Check failed");
        }
        return allGood ? kExitOk : kExitCameraProblem;
    }
    logger.info("Stopped");
    return exitCode;
}

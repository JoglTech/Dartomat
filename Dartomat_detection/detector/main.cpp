// dartomat-detector -- the detection as a program for the Raspberry Pi.
//
//   dartomat-detector --init-config      find the cameras, write a configuration
//   dartomat-detector --check            run the cameras briefly and report on them
//   dartomat-detector                    run until Ctrl+C / SIGTERM
//   dartomat-detector --replay <folder>  use a recording instead of cameras
//
// So far it captures from the cameras and logs the messages the app would
// get; detection and the Bluetooth link follow (see PROJECT_PLAN.md).

#include <cmath>
#include <iomanip>
#include <iostream>
#include <sstream>

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QFile>
#include <QStandardPaths>
#include <QTimer>

#include <opencv2/core.hpp>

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
constexpr int kFinishedCheckIntervalMs = 100;
// Slower than this share of the configured frame rate fails the check.
constexpr double kMinFrameRateShare = 0.9;

QString defaultLogPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/dartomat/detector.log");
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

} // namespace

int main(int argc, char *argv[])
{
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
                                         QStringLiteral("Run the cameras briefly, report on them, then exit."));
    const QCommandLineOption replayOption(QStringLiteral("replay"),
                                          QStringLiteral("Use a recording instead of the cameras. No configuration "
                                                         "needed. With --check at full speed."),
                                          QStringLiteral("folder"));
    parser.addOptions({ configOption, initOption, checkOption, replayOption });
    parser.process(app);

    const QString configPath = parser.value(configOption);
    if (parser.isSet(initOption)) {
        return initConfig(configPath);
    }
    const bool checking = parser.isSet(checkOption);
    const bool replaying = parser.isSet(replayOption);

    Logger logger;
    CaptureConfig capture;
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
        cameras = createLiveCameras(*config, logger);
    }

    const common::DartomatProtocol protocol;
    DartDetector detector(std::move(cameras), logger);
    detector.setMessageHandler([&logger, &protocol](const common::DeviceMessage &message) {
        logger.info("-> " + protocol.encode(message));
    });
    if (!detector.start()) {
        return kExitCameraProblem;
    }

    quitOnSignal(app);
    QTimer finishedTimer;
    QObject::connect(&finishedTimer, &QTimer::timeout, &app, [&detector] {
        if (detector.getCameras().isFinished()) {
            QCoreApplication::quit();
        }
    });
    finishedTimer.start(kFinishedCheckIntervalMs);
    if (checking && !replaying) {
        QTimer::singleShot(kCheckDurationMs, &app, &QCoreApplication::quit);
        logger.info("Checking the cameras for " + std::to_string(kCheckDurationMs / 1000) + " seconds");
    } else if (!checking) {
        logger.info("Running, stop with Ctrl+C (dart detection is not implemented yet)");
    }

    const int exitCode = app.exec();
    detector.stop();
    const bool allGood = reportCameras(detector.getCameras(), capture, logger);
    if (checking) {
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

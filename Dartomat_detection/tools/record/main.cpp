// dartomat-record -- records all cameras while darts are thrown, together
// with what was really hit. The recordings are what the detection is
// developed with and measured against.
//
//   dartomat-record [folder]     default: recordings/<date>_<time>
//
// After every dart type what it hit (t20, d16, s5, bull, bullseye, miss),
// and "takeout" after pulling the darts. "undo" takes back the last entry,
// "quit" ends the recording.

#include <iomanip>
#include <iostream>
#include <sstream>

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QTimer>

#include "host/HostSupport.h"
#include "logging/Logger.h"
#include "protocol/DartShorthand.h"
#include "protocol/DartomatProtocol.h"
#include "recording/RecordingWriter.h"
#include "vision/CameraGroup.h"
#include "vision/LiveCamera.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

constexpr int kProblemCheckIntervalMs = 1000;

void printHelp()
{
    std::cout << "After each dart: t20 d16 s5 | bull | bullseye | miss    Darts pulled: takeout\n"
                 "undo = take back the last entry    quit = end the recording" << std::endl;
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Records the dart cameras"));
    parser.addHelpOption();
    parser.addPositionalArgument(QStringLiteral("folder"), QStringLiteral("Where to save the recording."),
                                 QStringLiteral("[folder]"));
    const QCommandLineOption configOption({ QStringLiteral("c"), QStringLiteral("config") },
                                          QStringLiteral("Configuration file (default: %1).").arg(defaultConfigPath()),
                                          QStringLiteral("file"), defaultConfigPath());
    parser.addOption(configOption);
    parser.process(app);

    const QString folder = parser.positionalArguments().isEmpty()
        ? QStringLiteral("recordings/") + QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"))
        : parser.positionalArguments().constFirst();

    Logger logger;
    const auto config = loadConfigOrLog(parser.value(configOption), logger);
    if (!config) {
        return kExitConfigProblem;
    }

    CameraGroup cameras(createLiveCameras(*config, logger));
    if (!cameras.open().empty()) {
        return kExitCameraProblem;
    }
    std::vector<std::string> names;
    for (std::size_t i = 0; i < cameras.getCameraCount(); ++i) {
        names.push_back(cameras.getCameraName(i));
    }

    RecordingWriter writer;
    std::string error;
    if (!writer.open(folder.toStdString(), config->capture, names, error)) {
        logger.error("Cannot record: " + error);
        return kExitConfigProblem;
    }
    cameras.setFrameHandler([&writer](std::size_t camera, const Frame &frame) { writer.addFrame(camera, frame); });
    cameras.setStatusHandler([&logger, &names](std::size_t camera, bool working) {
        if (working) {
            logger.info("Camera \"" + names[camera] + "\" works again");
        } else {
            logger.error("Camera \"" + names[camera] + "\" stopped delivering pictures");
        }
    });
    cameras.start();
    logger.info("Recording to " + folder.toStdString());
    printHelp();

    const common::DartomatProtocol protocol;
    int darts = 0;
    readConsole(app, [&](const std::string &input) {
        const std::string text = QString::fromStdString(input).trimmed().toLower().toStdString();
        if (text.empty()) {
            return;
        }
        if (text == "quit" || text == "exit") {
            QCoreApplication::quit();
        } else if (text == "undo") {
            if (writer.removeLastDart()) {
                --darts;
                std::cout << "Last entry removed, " << darts << " left" << std::endl;
            } else {
                std::cout << "Nothing to undo" << std::endl;
            }
        } else if (const auto message = common::parseDartShorthand(text)) {
            writer.addDart(*message);
            ++darts;
            std::cout << darts << ": " << protocol.encode(*message) << std::endl;
        } else {
            std::cout << "Not understood: \"" << text << "\"" << std::endl;
            printHelp();
        }
    });

    bool failed = false;
    std::uint64_t reportedDrops = 0;
    QTimer problemTimer;
    QObject::connect(&problemTimer, &QTimer::timeout, &app, [&] {
        const std::string problem = writer.getError();
        if (!problem.empty()) {
            logger.error("Recording stopped: " + problem);
            failed = true;
            QCoreApplication::quit();
            return;
        }
        const std::uint64_t drops = writer.getDroppedFrames();
        if (drops > reportedDrops) {
            logger.warning("The disk is too slow, " + std::to_string(drops) + " frames lost so far");
            reportedDrops = drops;
        }
    });
    problemTimer.start(kProblemCheckIntervalMs);

    quitOnSignal(app);
    app.exec();

    cameras.stop();
    writer.close();

    std::ostringstream summary;
    summary << std::fixed << std::setprecision(1) << "Saved " << folder.toStdString() << ": " << darts << " entries, "
            << static_cast<double>(writer.getWrittenBytes()) / (1024.0 * 1024.0) << " MB, "
            << writer.getDroppedFrames() << " frames lost";
    logger.info(summary.str());
    for (std::size_t i = 0; i < cameras.getCameraCount(); ++i) {
        const CameraStats stats = cameras.getStats(i);
        std::ostringstream line;
        line << std::fixed << std::setprecision(1) << "  " << names[i] << ": " << stats.frames << " frames, "
             << stats.getFramesPerSecond() << " fps";
        logger.info(line.str());
    }
    return failed ? kExitCameraProblem : kExitOk;
}

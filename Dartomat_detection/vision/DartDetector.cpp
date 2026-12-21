#include "vision/DartDetector.h"

#include "detection/Diagnostics.h"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <utility>

namespace dartomat::detection {

namespace {

// Somebody may just be standing in front of the board: only complain to the
// app when it lasts (one attempt per second).
constexpr int kFailuresUntilError = 5;

// Darts are usually seen within half a millimetre.
constexpr double kDoubtfulDisagreement = 1.0; // mm

} // namespace

DartDetector::DartDetector(std::vector<std::unique_ptr<CameraSource>> cameras, Logger &logger)
    : mLogger(logger)
    , mRunning(false)
    , mCameras(std::move(cameras))
    , mCalibration(mCameras)
    , mDetection(mCameras.getCameraCount())
{
    mCameras.setStatusHandler([this](std::size_t camera, bool working) { onCameraStatusChanged(camera, working); });
    mCalibration.setResultHandler(
        [this](std::size_t camera, const CalibrationResult &result) { onCalibrationResult(camera, result); });
    mCameras.setFrameHandler([this](std::size_t camera, const Frame &frame) { mDetection.addFrame(camera, frame); });
    mDetection.setEventHandler([this](const BoardEvent &event) { onBoardEvent(event); });
}

DartDetector::~DartDetector()
{
    stop();
}

void DartDetector::setMessageHandler(MessageHandler handler)
{
    mMessageHandler = std::move(handler);
}

void DartDetector::setDiagnosticsFolder(const std::filesystem::path &folder)
{
    mDiagnosticsFolder = folder;
}

bool DartDetector::start()
{
    if (mRunning) {
        return true;
    }

    const std::vector<std::size_t> failed = mCameras.open();
    for (const std::size_t camera : failed) {
        emitMessage(common::DeviceMessage::error(static_cast<int>(DetectorError::CameraMissing),
                                                 "Camera " + mCameras.getCameraName(camera) + " not available"));
    }
    if (!failed.empty()) {
        mCameras.stop();
        return false;
    }

    mFailedCalibrations.assign(mCameras.getCameraCount(), 0);
    mDetection.start();
    mCameras.start();
    mCalibration.start();
    mRunning = true;
    return true;
}

void DartDetector::stop()
{
    mCameras.stop();
    mCalibration.stop();
    mDetection.stop();
    mRunning = false;
}

bool DartDetector::isRunning() const
{
    return mRunning;
}

const CameraGroup &DartDetector::getCameras() const
{
    return mCameras;
}

std::optional<CameraCalibration> DartDetector::getCalibration(std::size_t camera) const
{
    return mCalibration.getCalibration(camera);
}

bool DartDetector::isCalibrated() const
{
    return mCalibration.isComplete();
}

void DartDetector::onCameraStatusChanged(std::size_t camera, bool working)
{
    const std::string name = mCameras.getCameraName(camera);
    if (working) {
        mLogger.info("Camera \"" + name + "\" works again");
        mCalibration.recalibrate(camera); // it may have been moved
        return;
    }
    mDetection.setModel(camera, std::nullopt); // the others carry on
    mLogger.error("Camera \"" + name + "\" stopped delivering pictures, trying to reopen it");
    emitMessage(common::DeviceMessage::error(static_cast<int>(DetectorError::CameraLost),
                                             "Camera " + name + " stopped working"));
}

void DartDetector::onCalibrationResult(std::size_t camera, const CalibrationResult &result)
{
    const std::string name = mCameras.getCameraName(camera);
    int &failures = mFailedCalibrations[camera];
    if (result.calibration) {
        failures = 0;
        mDetection.setModel(camera, result.calibration->model);
        const cv::Vec3d position = result.calibration->model.getCameraPosition();
        std::ostringstream text;
        text << std::fixed << std::setprecision(1) << "Camera \"" << name << "\" calibrated, off by "
             << result.calibration->errorMillimetres << " mm, " << std::setprecision(0)
             << result.calibration->visibleShare * 100 << " % of the board's edges found; it is " << cv::norm(position)
             << " mm from the bull";
        mLogger.info(text.str());
        return;
    }

    ++failures;
    if (failures == 1) {
        mLogger.warning("Camera \"" + name + "\" not calibrated yet: " + result.problem + "; trying again");
    } else if (failures == kFailuresUntilError) {
        mLogger.error("Camera \"" + name + "\" still not calibrated: " + result.problem);
        emitMessage(common::DeviceMessage::error(static_cast<int>(DetectorError::NotCalibrated),
                                                 "Camera " + name + ": " + result.problem));
    }
}

void DartDetector::onBoardEvent(const BoardEvent &event)
{
    // How far the cameras are ahead of what is reported here.
    const auto delay = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::max(mCameras.getLatestFrame(0).timestamp - event.timestamp, std::chrono::microseconds(0)));
    std::ostringstream text;
    text << std::fixed << std::setprecision(1);
    switch (event.type) {
    case BoardEventType::Takeout:
        mLogger.debug("The board is empty again");
        emitMessage(common::DeviceMessage::takeout());
        return;
    case BoardEventType::Unclear:
        mLogger.warning("Something on the board changed that isn't recognized as a dart: " + event.problem);
        saveDiagnostics(event, mDiagnosticsFolder, mLogger);
        return;
    case BoardEventType::DartRemoved:
        text << "A dart was removed";
        break;
    case BoardEventType::Dart:
        text << "A dart arrived";
        break;
    }
    text << " at (" << event.dart.position.x << ", " << event.dart.position.y << ") mm, " << event.dart.wireDistance
         << " mm to the nearest wire, seen by " << event.dart.cameras << " cameras that agree within "
         << event.dart.disagreement << " mm; " << delay.count() << " ms after it came to rest";
    mLogger.info(text.str());
    if (event.type == BoardEventType::Dart) {
        emitMessage(toHitMessage(event.dart));
    }
    if (event.dart.disagreement > kDoubtfulDisagreement) {
        saveDiagnostics(event, mDiagnosticsFolder, mLogger);
    }
}

void DartDetector::emitMessage(const common::DeviceMessage &message)
{
    if (mMessageHandler) {
        mMessageHandler(message);
    }
}

} // namespace dartomat::detection

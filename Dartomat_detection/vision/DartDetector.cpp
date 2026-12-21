#include "vision/DartDetector.h"

#include <iomanip>
#include <sstream>
#include <utility>

namespace dartomat::detection {

namespace {

// Somebody may just be standing in front of the board: only complain to the
// app when it lasts (one attempt per second).
constexpr int kFailuresUntilError = 5;

} // namespace

DartDetector::DartDetector(std::vector<std::unique_ptr<CameraSource>> cameras, Logger &logger)
    : mLogger(logger)
    , mRunning(false)
    , mCameras(std::move(cameras))
    , mCalibration(mCameras)
{
    mCameras.setStatusHandler([this](std::size_t camera, bool working) { onCameraStatusChanged(camera, working); });
    mCalibration.setResultHandler(
        [this](std::size_t camera, const CalibrationResult &result) { onCalibrationResult(camera, result); });
}

DartDetector::~DartDetector()
{
    stop();
}

void DartDetector::setMessageHandler(MessageHandler handler)
{
    mMessageHandler = std::move(handler);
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

    mCameras.start();
    mFailedCalibrations.assign(mCameras.getCameraCount(), 0);
    mCalibration.start();
    mRunning = true;
    return true;
}

void DartDetector::stop()
{
    mCameras.stop();
    mCalibration.stop();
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

void DartDetector::emitMessage(const common::DeviceMessage &message)
{
    if (mMessageHandler) {
        mMessageHandler(message);
    }
}

} // namespace dartomat::detection

#include "vision/DartDetector.h"

#include "detection/Diagnostics.h"

#include <algorithm>
#include <chrono>
#include <cmath>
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
// Nearer to a wire a small error of the measurement changes the score.
// Generous while the accuracy is being worked on.
constexpr double kCloseToWire = 3.0; // mm

// In dim light the reason why a camera can't be calibrated keeps changing.
constexpr int kDarkFailures = 10;

common::DeviceMessage makeProblem(DetectorError type, const std::string &text)
{
    return common::DeviceMessage::problem(static_cast<int>(type), text);
}

} // namespace

DartDetector::DartDetector(std::vector<std::unique_ptr<CameraSource>> cameras, Logger &logger)
    : mLogger(logger)
    , mRunning(false)
    , mTooDark(false)
    , mRestless(false)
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

bool DartDetector::start(MissingCameras missingCameras)
{
    if (mRunning) {
        return true;
    }

    const std::vector<std::size_t> failed = mCameras.open();
    if (!failed.empty() && missingCameras == MissingCameras::Fail) {
        for (const std::size_t camera : failed) {
            emitError(DetectorError::CameraMissing, "Camera " + mCameras.getCameraName(camera) + " not available");
        }
        mCameras.stop();
        return false;
    }

    mFailedCalibrations.assign(mCameras.getCameraCount(), 0);
    mLastDarkFailures.assign(mCameras.getCameraCount(), -kDarkFailures);
    mReportedProblem.reset();
    {
        const std::lock_guard lock(mProblemMutex);
        mCameraProblems.assign(mCameras.getCameraCount(), std::nullopt);
        mTooDark = false;
        mRestless = false;
    }
    mDetection.start();
    mCameras.start(); // reports the ones that failed and keeps opening them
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

void DartDetector::recalibrate()
{
    mLogger.info("Calibrating all cameras anew, as asked");
    for (std::size_t camera = 0; camera < mCameras.getCameraCount(); ++camera) {
        // Without any model the detection starts afresh, as after connecting:
        // what the board looks like then is the empty board, nothing counted.
        // So this also gets it out of a state it doesn't find out of alone.
        mDetection.setModel(camera, std::nullopt);
        mCalibration.recalibrate(camera);
    }
}

void DartDetector::onCameraStatusChanged(std::size_t camera, bool working)
{
    const std::string name = mCameras.getCameraName(camera);
    if (working) {
        mLogger.info("Camera \"" + name + "\" works");
        mCalibration.recalibrate(camera); // it may have been moved
        return;
    }
    mDetection.setModel(camera, std::nullopt); // the others carry on
    if (mCameras.getStats(camera).frames == 0) {
        mLogger.error("Camera \"" + name + "\" isn't available, waiting for it");
        setCameraProblem(camera, makeProblem(DetectorError::CameraMissing, "Camera " + name + " not available"));
        return;
    }
    mLogger.error("Camera \"" + name + "\" stopped delivering pictures, trying to reopen it");
    setCameraProblem(camera, makeProblem(DetectorError::CameraLost, "Camera " + name + " stopped working"));
}

void DartDetector::onCalibrationResult(std::size_t camera, const CalibrationResult &result)
{
    const std::string name = mCameras.getCameraName(camera);
    int &failures = mFailedCalibrations[camera];
    if (result.calibration) {
        failures = 0;
        mLastDarkFailures[camera] = -kDarkFailures;
        setCameraProblem(camera, std::nullopt);
        if (result.moved) {
            mLogger.warning("Camera \"" + name + "\" was moved");
        }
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
    }
    if (result.tooDark) {
        mLastDarkFailures[camera] = failures;
    }
    if (failures < kFailuresUntilError) {
        return;
    }
    if (failures == kFailuresUntilError) {
        mLogger.error("Camera \"" + name + "\" still not calibrated: " + result.problem);
    }
    if (failures - mLastDarkFailures[camera] < kDarkFailures) {
        setCameraProblem(camera, makeProblem(DetectorError::TooDark, "Too dark to see the board"));
    } else {
        setCameraProblem(camera, makeProblem(DetectorError::NotCalibrated, "Camera " + name + ": " + result.problem));
    }
}

void DartDetector::onBoardEvent(const BoardEvent &event)
{
    // How far the cameras are ahead of what is reported here.
    std::chrono::microseconds latest = event.timestamp;
    for (std::size_t i = 0; i < mCameras.getCameraCount(); ++i) {
        latest = std::max(latest, mCameras.getStats(i).lastTimestamp);
    }
    const auto delay = std::chrono::duration_cast<std::chrono::milliseconds>(latest - event.timestamp);
    std::ostringstream text;
    text << std::fixed << std::setprecision(1);
    switch (event.type) {
    case BoardEventType::Takeout:
        mLogger.debug("The board is empty again");
        emitMessage(common::DeviceMessage::takeout());
        mCalibration.verify(); // whoever pulled the darts may have touched a camera
        return;
    case BoardEventType::DartsRemoved:
        mLogger.info("Several darts were removed");
        return;
    case BoardEventType::Unclear:
        mLogger.warning("Something on the board changed that isn't recognized as a dart: " + event.problem);
        emitError(DetectorError::DartNotRecognized, "Dart not recognized, please enter it");
        saveDiagnostics(event, mDiagnosticsFolder, mLogger);
        return;
    case BoardEventType::Disturbed:
        mLogger.warning("The view of the board changed (light, camera or somebody in front of it): " + event.problem);
        saveDiagnostics(event, mDiagnosticsFolder, mLogger);
        mCalibration.verify();
        return;
    case BoardEventType::TooDark:
        mLogger.warning("Too dark to detect darts " + event.problem);
        setDetectionProblem(DetectorError::TooDark, true);
        return;
    case BoardEventType::BrightAgain:
        mLogger.info("Bright enough again");
        setDetectionProblem(DetectorError::TooDark, false);
        return;
    case BoardEventType::Restless:
        mLogger.warning("The picture doesn't come to rest, so no darts are detected: " + event.problem);
        setDetectionProblem(DetectorError::Restless, true);
        return;
    case BoardEventType::CalmAgain:
        mLogger.info("The picture is at rest again");
        setDetectionProblem(DetectorError::Restless, false);
        return;
    case BoardEventType::Ready:
        mLogger.info("Ready for darts; the board as it is now counts as empty");
        return;
    case BoardEventType::DartRemoved:
        text << "A dart was removed, " << event.dartCount << " left,";
        break;
    case BoardEventType::Dart:
        text << "Dart " << event.dartCount << " arrived";
        break;
    }
    text << " at (" << event.dart.position.x << ", " << event.dart.position.y << ") mm, " << event.dart.wireDistance
         << " mm to the nearest wire, seen by " << event.dart.cameras << " cameras that agree within "
         << event.dart.disagreement << " mm; " << delay.count() << " ms after it came to rest";
    mLogger.info(text.str());
    if (event.type == BoardEventType::Dart) {
        // With the distance from the centre, for deciding a bull-off.
        const common::DeviceMessage field = toHitMessage(event.dart);
        emitMessage(common::DeviceMessage::hit(field.getHitSector(), field.getHitRing(),
                                               std::hypot(event.dart.position.x, event.dart.position.y)));
        if (event.dart.disagreement > std::max(kDoubtfulDisagreement, event.dart.wireDistance)) {
            emitError(DetectorError::DartUncertain, "Close to a wire, please check the last dart");
        }
    }
    if (event.dart.disagreement > kDoubtfulDisagreement || event.dart.wireDistance < kCloseToWire) {
        saveDiagnostics(event, mDiagnosticsFolder, mLogger);
    }
}

std::optional<common::DeviceMessage> DartDetector::getProblem() const
{
    const std::lock_guard lock(mProblemMutex);
    const auto isDark = [](const auto &problem) {
        return problem && problem->getErrorCode() == static_cast<int>(DetectorError::TooDark);
    };
    // Light comes first, the rest may only be a consequence.
    if (mTooDark || std::any_of(mCameraProblems.begin(), mCameraProblems.end(), isDark)) {
        return makeProblem(DetectorError::TooDark, "Too dark to see the board");
    }
    for (const auto &problem : mCameraProblems) {
        if (problem) {
            return problem;
        }
    }
    if (mRestless) {
        return makeProblem(DetectorError::Restless, "The picture doesn't come to rest (movement or flickering light)");
    }
    return std::nullopt;
}

void DartDetector::setCameraProblem(std::size_t camera, std::optional<common::DeviceMessage> problem)
{
    {
        const std::lock_guard lock(mProblemMutex);
        mCameraProblems[camera] = std::move(problem);
    }
    reportProblem();
}

void DartDetector::setDetectionProblem(DetectorError type, bool present)
{
    {
        const std::lock_guard lock(mProblemMutex);
        (type == DetectorError::TooDark ? mTooDark : mRestless) = present;
    }
    reportProblem();
}

void DartDetector::reportProblem()
{
    const std::lock_guard lock(mReportMutex);
    const auto problem = getProblem();
    const auto textOf = [](const auto &message) { return message ? message->getErrorMessage() : std::string(); };
    if (textOf(problem) == textOf(mReportedProblem)) {
        return;
    }
    mReportedProblem = problem;
    emitMessage(problem.value_or(common::DeviceMessage::ready()));
}

void DartDetector::emitError(DetectorError error, const std::string &text)
{
    emitMessage(common::DeviceMessage::error(static_cast<int>(error), text));
}

void DartDetector::emitMessage(const common::DeviceMessage &message)
{
    if (mMessageHandler) {
        mMessageHandler(message);
    }
}

} // namespace dartomat::detection

#ifndef DARTOMAT_DETECTION_VISION_DARTDETECTOR_H
#define DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "calibration/AutoCalibration.h"
#include "detection/DetectionWorker.h"
#include "logging/Logger.h"
#include "protocol/DeviceMessage.h"
#include "vision/CameraGroup.h"

namespace dartomat::detection {

// Codes of the ERROR and PROBLEM messages sent to the app. What keeps the
// detection from working (1, 2, 3, 6, 8) is a PROBLEM; READY follows once there
// is none any more.
enum class DetectorError
{
    CameraMissing = 1, // not there since the start
    CameraLost = 2, // stopped working while running
    NotCalibrated = 3, // can't make out the board; it keeps trying
    DartNotRecognized = 4, // something new is in the board, but its field is unknown
    // 5 was DartFellOut, no longer reported: pulled darts were taken for it
    TooDark = 6,
    DartUncertain = 7, // the dart just reported may be in the neighbouring field
    Restless = 8 // something in the pictures moves or flickers all the time
};

// The detection as its hosts see it: give it cameras (live or a recording),
// start it, receive messages. It knows nothing about Bluetooth or the app --
// the host decides where the messages go (BLE on the Pi, in-process in the
// app's all-in-one mode).
//
// It calibrates itself after every start, whenever a camera comes back and
// when one was moved, and detects darts as soon as two cameras are
// calibrated. The board as it is at that moment counts as empty.
class DartDetector
{
public:
    using MessageHandler = std::function<void(const common::DeviceMessage &)>;

    // The logger must outlive the detector.
    DartDetector(std::vector<std::unique_ptr<CameraSource>> cameras, Logger &logger);
    ~DartDetector();

    // Set before start(). Called from the detector's threads.
    void setMessageHandler(MessageHandler handler);

    // Set before start(). Keeps the pictures of everything that wasn't (or
    // only just) recognized there, to find out why. By default nowhere.
    void setDiagnosticsFolder(const std::filesystem::path &folder);

    // If a camera can't be opened, either starts without it and adds it as
    // soon as it is there, or returns false after an ERROR message for each.
    enum class MissingCameras
    {
        Fail,
        WaitFor
    };
    bool start(MissingCameras missingCameras = MissingCameras::Fail);
    void stop();
    bool isRunning() const;

    // Frame rates, latest pictures, end of a recording.
    const CameraGroup &getCameras() const;

    // Empty until the camera is calibrated.
    std::optional<CameraCalibration> getCalibration(std::size_t camera) const;
    bool isCalibrated() const; // all cameras
    // Forgets the calibration of all cameras and makes new ones (asked for
    // by the user, e.g. after a camera was bumped). The detection starts
    // afresh too, like after connecting: the board as it looks once they
    // are calibrated is the empty board.
    void recalibrate();

    // The most important PROBLEM at the moment, for an app that connects
    // later. Can be called from any thread, but not by the message handler.
    std::optional<common::DeviceMessage> getProblem() const;

private:
    void onCameraStatusChanged(std::size_t camera, bool working);
    void onCalibrationResult(std::size_t camera, const CalibrationResult &result);
    void onBoardEvent(const BoardEvent &event);
    void emitMessage(const common::DeviceMessage &message);
    void emitError(DetectorError error, const std::string &text);
    void setCameraProblem(std::size_t camera, std::optional<common::DeviceMessage> problem);
    void setDetectionProblem(DetectorError type, bool present);
    void reportProblem(); // if it changed

    Logger &mLogger;
    MessageHandler mMessageHandler;
    std::filesystem::path mDiagnosticsFolder;
    bool mRunning;
    std::vector<int> mFailedCalibrations; // per camera, in a row; only used by the calibration's thread
    std::vector<int> mLastDarkFailures; // the last of those because of darkness; likewise
    mutable std::mutex mProblemMutex;
    std::vector<std::optional<common::DeviceMessage>> mCameraProblems; // guarded by mProblemMutex, like the next two
    bool mTooDark;
    bool mRestless;
    std::mutex mReportMutex; // keeps the messages in order
    std::optional<common::DeviceMessage> mReportedProblem; // guarded by mReportMutex
    // Last, because their threads use the members above.
    CameraGroup mCameras;
    AutoCalibration mCalibration;
    DetectionWorker mDetection;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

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

// Codes of the ERROR messages sent to the app.
enum class DetectorError
{
    CameraMissing = 1, // not there at the start
    CameraLost = 2, // stopped working while running
    NotCalibrated = 3, // can't make out the board; it keeps trying
    DartNotRecognized = 4, // something new is in the board, but its field is unknown
    DartFellOut = 5, // a dart that was reported before
    TooDark = 6, // no darts can be detected
    DartUncertain = 7 // the dart just reported may be in the neighbouring field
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

    // Returns false, after an ERROR message per missing camera, if not all
    // cameras can be opened.
    bool start();
    void stop();
    bool isRunning() const;

    // Frame rates, latest pictures, end of a recording.
    const CameraGroup &getCameras() const;

    // Empty until the camera is calibrated.
    std::optional<CameraCalibration> getCalibration(std::size_t camera) const;
    bool isCalibrated() const; // all cameras

    // The ERROR messages about what still keeps the detection from working,
    // for an app that connects later. Can be called from any thread.
    std::vector<common::DeviceMessage> getOpenProblems() const;

private:
    void onCameraStatusChanged(std::size_t camera, bool working);
    void onCalibrationResult(std::size_t camera, const CalibrationResult &result);
    void onBoardEvent(const BoardEvent &event);
    void emitMessage(const common::DeviceMessage &message);
    void emitError(DetectorError error, const std::string &text);
    void setTooDark(bool tooDark);
    void setOpenProblem(std::size_t camera, std::optional<common::DeviceMessage> problem);

    Logger &mLogger;
    MessageHandler mMessageHandler;
    std::filesystem::path mDiagnosticsFolder;
    bool mRunning;
    std::vector<int> mFailedCalibrations; // per camera, in a row; only used by the calibration's thread
    mutable std::mutex mProblemMutex;
    std::vector<std::optional<common::DeviceMessage>> mOpenProblems; // per camera, guarded by mProblemMutex
    bool mTooDark; // for the detection; guarded by mProblemMutex
    // Last, because their threads use the members above.
    CameraGroup mCameras;
    AutoCalibration mCalibration;
    DetectionWorker mDetection;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

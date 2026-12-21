#ifndef DARTOMAT_DETECTION_VISION_DARTDETECTOR_H
#define DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

#include <functional>
#include <memory>
#include <vector>

#include "logging/Logger.h"
#include "protocol/DeviceMessage.h"
#include "vision/CameraGroup.h"

namespace dartomat::detection {

// Codes of the ERROR messages sent to the app.
enum class DetectorError
{
    CameraMissing = 1, // not there at the start
    CameraLost = 2     // stopped working while running
};

// The detection as its hosts see it: give it cameras (live or a recording),
// start it, receive messages. It knows nothing about Bluetooth or the app --
// the host decides where the messages go (BLE on the Pi, in-process in the
// app's all-in-one mode).
//
// So far it only watches over the cameras; detecting darts follows in
// Phase 4 (see PROJECT_PLAN.md).
class DartDetector
{
public:
    using MessageHandler = std::function<void(const common::DeviceMessage &)>;

    // The logger must outlive the detector.
    DartDetector(std::vector<std::unique_ptr<CameraSource>> cameras, Logger &logger);

    // Set before start(). Called from the detector's threads.
    void setMessageHandler(MessageHandler handler);

    // Returns false, after an ERROR message per missing camera, if not all
    // cameras can be opened.
    bool start();
    void stop();
    bool isRunning() const;

    // Frame rates, latest pictures, end of a recording.
    const CameraGroup &getCameras() const;

private:
    void onCameraStatusChanged(std::size_t camera, bool working);
    void emitMessage(const common::DeviceMessage &message);

    Logger &mLogger;
    MessageHandler mMessageHandler;
    bool mRunning;
    CameraGroup mCameras; // last: its threads use the members above
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

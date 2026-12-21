#ifndef DARTOMAT_DETECTION_VISION_DARTDETECTOR_H
#define DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

#include <functional>

#include "config/DetectorConfig.h"
#include "logging/Logger.h"
#include "protocol/DeviceMessage.h"

namespace dartomat::detection {

// Codes of the ERROR messages sent to the app.
enum class DetectorError
{
    CameraMissing = 1
};

// The detection as its hosts see it: configure, start, receive messages.
// It knows nothing about Bluetooth or the app -- the host decides where the
// messages go (BLE on the Pi, in-process in the app's all-in-one mode).
//
// So far it only checks the cameras; capturing and detecting darts follow
// in the next phases (see PROJECT_PLAN.md).
class DartDetector
{
public:
    using MessageHandler = std::function<void(const common::DeviceMessage &)>;

    // The logger must outlive the detector.
    DartDetector(const DetectorConfig &config, Logger &logger);

    void setMessageHandler(MessageHandler handler);

    // Returns false, after an ERROR message per missing camera, if not all
    // enabled cameras are there.
    bool start();
    void stop();
    bool isRunning() const;

private:
    void emitMessage(const common::DeviceMessage &message);

    DetectorConfig mConfig;
    Logger &mLogger;
    MessageHandler mMessageHandler;
    bool mRunning;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_DARTDETECTOR_H

#include "vision/DartDetector.h"

#include <utility>

namespace dartomat::detection {

DartDetector::DartDetector(std::vector<std::unique_ptr<CameraSource>> cameras, Logger &logger)
    : mLogger(logger)
    , mRunning(false)
    , mCameras(std::move(cameras))
{
    mCameras.setStatusHandler([this](std::size_t camera, bool working) { onCameraStatusChanged(camera, working); });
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
    mRunning = true;
    return true;
}

void DartDetector::stop()
{
    mCameras.stop();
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

void DartDetector::onCameraStatusChanged(std::size_t camera, bool working)
{
    const std::string name = mCameras.getCameraName(camera);
    if (working) {
        mLogger.info("Camera \"" + name + "\" works again");
        return;
    }
    mLogger.error("Camera \"" + name + "\" stopped delivering pictures, trying to reopen it");
    emitMessage(common::DeviceMessage::error(static_cast<int>(DetectorError::CameraLost),
                                             "Camera " + name + " stopped working"));
}

void DartDetector::emitMessage(const common::DeviceMessage &message)
{
    if (mMessageHandler) {
        mMessageHandler(message);
    }
}

} // namespace dartomat::detection

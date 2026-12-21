#include "vision/DartDetector.h"

#include <filesystem>
#include <system_error>
#include <utility>

namespace dartomat::detection {

DartDetector::DartDetector(const DetectorConfig &config, Logger &logger)
    : mConfig(config)
    , mLogger(logger)
    , mRunning(false)
{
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

    bool allFound = true;
    for (const CameraConfig &camera : mConfig.cameras) {
        if (!camera.enabled) {
            mLogger.info("Camera \"" + camera.name + "\" is disabled");
            continue;
        }
        std::error_code error;
        const auto device = std::filesystem::canonical(camera.path, error);
        if (error) {
            allFound = false;
            mLogger.error("Camera \"" + camera.name + "\" not found at " + camera.path);
            emitMessage(common::DeviceMessage::error(static_cast<int>(DetectorError::CameraMissing),
                                                     "Camera " + camera.name + " not found"));
            continue;
        }
        mLogger.info("Camera \"" + camera.name + "\" found: " + device.string());
    }

    mRunning = allFound;
    return mRunning;
}

void DartDetector::stop()
{
    mRunning = false;
}

bool DartDetector::isRunning() const
{
    return mRunning;
}

void DartDetector::emitMessage(const common::DeviceMessage &message)
{
    if (mMessageHandler) {
        mMessageHandler(message);
    }
}

} // namespace dartomat::detection

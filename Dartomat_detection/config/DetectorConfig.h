#ifndef DARTOMAT_DETECTION_CONFIG_DETECTORCONFIG_H
#define DARTOMAT_DETECTION_CONFIG_DETECTORCONFIG_H

#include <string>
#include <vector>

#include "logging/Logger.h"

namespace dartomat::detection {

struct CameraConfig
{
    std::string name;
    // On the Pi a /dev/v4l/by-path/... link, i.e. the USB port: identical
    // cameras can't be told apart any other way, and /dev/videoN may change.
    std::string path;
    bool enabled = true;
};

// Shared by all cameras. Exposure and white balance are fixed so that the
// picture only changes when something on the board changes.
struct CaptureConfig
{
    int width = 1280;
    int height = 720;
    int framesPerSecond = 30;
    int exposure = 166;      // in 0.1 ms
    int whiteBalance = 4600; // in Kelvin
};

struct LoggingConfig
{
    LogLevel level = LogLevel::Info;
    std::string file; // empty: the program's default location
};

// Everything the detection can be configured with. Detection thresholds and
// calibration data join in the phases that introduce them.
struct DetectorConfig
{
    std::string boardName = "Dartomat Board"; // shown in the app's device list
    std::vector<CameraConfig> cameras;
    CaptureConfig capture;
    LoggingConfig logging;
};

// One message per problem that makes the configuration unusable; empty if
// it's fine. Doesn't check whether the cameras are plugged in.
std::vector<std::string> validate(const DetectorConfig &config);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CONFIG_DETECTORCONFIG_H

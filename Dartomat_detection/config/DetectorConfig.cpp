#include "config/DetectorConfig.h"

#include <set>

namespace dartomat::detection {

namespace {

// Two views are the minimum for a position on the board.
constexpr int kMinCameras = 2;

} // namespace

std::vector<std::string> validate(const DetectorConfig &config)
{
    std::vector<std::string> problems;

    if (config.boardName.empty()) {
        problems.push_back("boardName is empty");
    }

    int enabledCameras = 0;
    std::set<std::string> names;
    std::set<std::string> paths;
    for (const CameraConfig &camera : config.cameras) {
        if (camera.name.empty()) {
            problems.push_back("a camera has no name");
        } else if (!names.insert(camera.name).second) {
            problems.push_back("camera name \"" + camera.name + "\" is used twice");
        }
        if (camera.path.empty()) {
            problems.push_back("camera \"" + camera.name + "\" has no path");
        } else if (!paths.insert(camera.path).second) {
            problems.push_back("camera path \"" + camera.path + "\" is used twice");
        }
        if (camera.enabled) {
            ++enabledCameras;
        }
    }
    if (enabledCameras < kMinCameras) {
        problems.push_back("at least " + std::to_string(kMinCameras) + " enabled cameras are needed, found "
                           + std::to_string(enabledCameras));
    }

    const auto requirePositive = [&problems](int value, const std::string &name) {
        if (value <= 0) {
            problems.push_back("capture." + name + " must be greater than 0");
        }
    };
    requirePositive(config.capture.width, "width");
    requirePositive(config.capture.height, "height");
    requirePositive(config.capture.framesPerSecond, "framesPerSecond");
    requirePositive(config.capture.exposure, "exposure");
    requirePositive(config.capture.whiteBalance, "whiteBalance");

    return problems;
}

} // namespace dartomat::detection

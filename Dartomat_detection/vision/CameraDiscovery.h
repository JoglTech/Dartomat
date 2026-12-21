#ifndef DARTOMAT_DETECTION_VISION_CAMERADISCOVERY_H
#define DARTOMAT_DETECTION_VISION_CAMERADISCOVERY_H

#include <filesystem>
#include <string>
#include <vector>

namespace dartomat::detection {

struct DiscoveredCamera
{
    std::string path;   // stable link for the USB port, goes into the config
    std::string device; // what it currently points to, e.g. /dev/video0
};

// Finds the connected USB cameras by the port they're plugged into, sorted
// by path. Linux only (udev's links); empty elsewhere. The folder is a
// parameter for the tests.
std::vector<DiscoveredCamera> discoverCameras(const std::filesystem::path &folder = "/dev/v4l/by-path");

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_CAMERADISCOVERY_H

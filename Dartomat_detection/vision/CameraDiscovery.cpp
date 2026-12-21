#include "vision/CameraDiscovery.h"

#include <algorithm>
#include <map>
#include <system_error>

namespace dartomat::detection {

std::vector<DiscoveredCamera> discoverCameras(const std::filesystem::path &folder)
{
    // Newer udev versions create two links per camera ("-usb-" and
    // "-usbv2-"), so collect by device and keep one link each.
    std::map<std::string, std::string> pathByDevice;

    std::error_code error;
    for (const auto &entry : std::filesystem::directory_iterator(folder, error)) {
        const std::string name = entry.path().filename().string();
        // "index0" is the picture; higher ones carry only metadata. Links
        // without "usb" are the Pi's own video hardware.
        if (name.find("-usb") == std::string::npos || !name.ends_with("-video-index0")) {
            continue;
        }
        std::error_code linkError;
        const std::string device = std::filesystem::canonical(entry.path(), linkError).string();
        if (linkError) {
            continue;
        }
        const std::string path = entry.path().string();
        const auto [known, inserted] = pathByDevice.try_emplace(device, path);
        if (!inserted && name.find("-usb-") != std::string::npos) {
            known->second = path;
        }
    }

    std::vector<DiscoveredCamera> cameras;
    for (const auto &[device, path] : pathByDevice) {
        cameras.push_back({ path, device });
    }
    std::sort(cameras.begin(), cameras.end(),
              [](const DiscoveredCamera &a, const DiscoveredCamera &b) { return a.path < b.path; });
    return cameras;
}

} // namespace dartomat::detection

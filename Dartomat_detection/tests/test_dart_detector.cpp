// Unit tests for vision/ (CameraDiscovery, DartDetector). Cameras are
// stand-in files, laid out like /dev on the Pi.

#include <vector>

#include "tests/TestSupport.h"
#include "vision/CameraDiscovery.h"
#include "vision/DartDetector.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

void testDiscovery()
{
    const TemporaryFolder folder;
    const auto links = folder.getPath() / "by-path";
    std::filesystem::create_directories(links);
    for (const char *device : { "video0", "video1", "video2", "video23" }) {
        writeFile(folder.getPath() / device, "");
    }
    const auto link = [&](const char *device, const char *name) {
        std::filesystem::create_symlink(folder.getPath() / device, links / name);
    };
    link("video2", "platform-xhci-hcd.1-usb-0:1:1.0-video-index0");
    link("video2", "platform-xhci-hcd.1-usbv2-0:1:1.0-video-index0");
    link("video0", "platform-xhci-hcd.0-usbv2-0:1:1.0-video-index0");
    link("video0", "platform-xhci-hcd.0-usb-0:1:1.0-video-index0");
    link("video1", "platform-xhci-hcd.0-usb-0:1:1.0-video-index1");
    link("video23", "platform-1000880000.pisp_be-video-index0");
    link("gone", "platform-xhci-hcd.0-usb-0:2:1.0-video-index0");

    const auto cameras = discoverCameras(links);
    expect(cameras.size() == 2, "one entry per USB camera; metadata, Pi hardware and dead links are skipped");
    if (cameras.size() == 2) {
        expect(cameras[0].device.ends_with("video0") && cameras[1].device.ends_with("video2"), "sorted by port");
        expect(cameras[0].path.find("-usb-") != std::string::npos && cameras[1].path.find("-usb-") != std::string::npos,
               "the same kind of link is used for every camera");
    }
    expect(discoverCameras(folder.getPath() / "missing").empty(), "no folder, no cameras");
}

void testDetectorStart()
{
    const TemporaryFolder folder;
    const std::string first = (folder.getPath() / "a").string();
    const std::string second = (folder.getPath() / "b").string();
    writeFile(first, "");

    DetectorConfig config;
    config.cameras = { { "cam1", first, true }, { "cam2", second, true }, { "cam3", "/does/not/exist", false } };
    Logger logger(LogLevel::Error, false);
    DartDetector detector(config, logger);
    std::vector<common::DeviceMessage> messages;
    detector.setMessageHandler([&messages](const common::DeviceMessage &message) { messages.push_back(message); });

    expect(!detector.start() && !detector.isRunning(), "doesn't start with a camera missing");
    expect(messages.size() == 1, "one message per missing camera, none for disabled ones");
    if (messages.size() == 1) {
        expect(messages[0].getType() == common::DeviceMessageType::Error && messages[0].getErrorCode() == 1
                   && messages[0].getErrorMessage().find("cam2") != std::string::npos,
               "the ERROR message names the camera");
    }

    writeFile(second, "");
    expect(detector.start() && detector.isRunning(), "starts once the camera is there");
    expect(messages.size() == 1, "no further messages");
    detector.stop();
    expect(!detector.isRunning(), "stops");
}

} // namespace

int main()
{
    testDiscovery();
    testDetectorStart();
    return reportResult();
}

// Unit tests for vision/ (CameraDiscovery, CameraGroup, DartDetector), with
// stand-ins for the cameras.

#include <atomic>
#include <cmath>
#include <mutex>
#include <vector>

#include "tests/TestCameras.h"
#include "tests/TestSupport.h"
#include "vision/CameraDiscovery.h"
#include "vision/CameraGroup.h"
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

// The messages arrive on the camera threads.
class MessageLog
{
public:
    void add(const common::DeviceMessage &message)
    {
        const std::lock_guard lock(mMutex);
        mMessages.push_back(message);
    }
    std::vector<common::DeviceMessage> get() const
    {
        const std::lock_guard lock(mMutex);
        return mMessages;
    }

private:
    mutable std::mutex mMutex;
    std::vector<common::DeviceMessage> mMessages;
};

struct TwoCameras
{
    std::shared_ptr<FakeCameraControl> first = std::make_shared<FakeCameraControl>();
    std::shared_ptr<FakeCameraControl> second = std::make_shared<FakeCameraControl>();

    std::vector<std::unique_ptr<CameraSource>> create() const
    {
        std::vector<std::unique_ptr<CameraSource>> cameras;
        cameras.push_back(std::make_unique<FakeCamera>("cam1", first));
        cameras.push_back(std::make_unique<FakeCamera>("cam2", second));
        return cameras;
    }
};

void testCamerasRunInParallel()
{
    const TwoCameras two;
    CameraGroup group(two.create());
    std::atomic<int> handled { 0 };
    group.setFrameHandler([&handled](std::size_t, const Frame &) { ++handled; });
    expect(group.open().empty(), "both cameras open");
    group.start();
    expect(waitUntil([&] { return group.getStats(0).frames >= 20 && group.getStats(1).frames >= 20; }),
           "both cameras deliver");
    expect(!group.isFinished(), "live cameras never finish");
    group.stop();

    const CameraStats stats = group.getStats(0);
    expect(stats.bytes == stats.frames * 10, "bytes are counted");
    expect(std::abs(stats.getFramesPerSecond() - 100) < 0.01, "frame rate comes from the timestamps");
    expect(static_cast<std::uint64_t>(handled) == stats.frames + group.getStats(1).frames, "every frame is handled");
    expect(group.getLatestFrame(0).timestamp == stats.lastTimestamp, "the latest frame is kept");
}

void testLostCameraRecovers()
{
    const TwoCameras two;
    CameraGroup group(two.create(), std::chrono::milliseconds(5));
    std::atomic<int> lost { 0 };
    std::atomic<int> back { 0 };
    group.setStatusHandler([&](std::size_t camera, bool working) {
        expect(camera == 1, "only the affected camera is reported");
        ++(working ? back : lost);
    });
    group.open();
    group.start();
    waitUntil([&] { return group.getStats(1).frames > 0; });

    two.second->available = false;
    expect(waitUntil([&] { return lost == 1; }), "a lost camera is reported");
    const auto before = group.getStats(0).frames;
    expect(waitUntil([&] { return group.getStats(0).frames > before + 10; }), "the other camera carries on");
    two.second->available = true;
    expect(waitUntil([&] { return back == 1; }), "it is reopened once it's back");
    expect(lost == 1, "the loss is reported only once");
    group.stop();
}

void testStopWhileCameraIsLost()
{
    const TwoCameras two;
    CameraGroup group(two.create(), std::chrono::minutes(10));
    std::atomic<bool> lost { false };
    group.setStatusHandler([&](std::size_t, bool) { lost = true; });
    group.open();
    group.start();
    two.first->available = false;
    waitUntil([&] { return lost.load(); });
    const auto begin = std::chrono::steady_clock::now();
    group.stop();
    expect(std::chrono::steady_clock::now() - begin < std::chrono::seconds(2), "stopping doesn't wait for the retry");
}

void testDetectorReportsCameras()
{
    const TwoCameras two;
    two.second->available = false;
    Logger logger(LogLevel::Error, false);
    DartDetector detector(two.create(), logger);
    MessageLog log;
    detector.setMessageHandler([&log](const common::DeviceMessage &message) { log.add(message); });

    expect(!detector.start() && !detector.isRunning(), "doesn't start with a camera missing");
    auto messages = log.get();
    expect(messages.size() == 1 && messages[0].getType() == common::DeviceMessageType::Error
               && messages[0].getErrorCode() == 1 && messages[0].getErrorMessage().find("cam2") != std::string::npos,
           "one ERROR message, naming the missing camera");

    two.second->available = true;
    expect(detector.start() && detector.isRunning(), "starts once the camera is there");
    two.first->available = false;
    expect(waitUntil([&] { return log.get().size() == 2; }), "a camera lost while running is reported");
    messages = log.get();
    expect(messages.size() == 2 && messages[1].getErrorCode() == 2
               && messages[1].getErrorMessage().find("cam1") != std::string::npos,
           "with its own error code and name");
    detector.stop();
    expect(!detector.isRunning(), "stops");
}

void testDetectorWaitsForCameras()
{
    const TwoCameras two;
    two.second->available = false;
    Logger logger(LogLevel::Error, false);
    DartDetector detector(two.create(), logger);
    MessageLog log;
    detector.setMessageHandler([&log](const common::DeviceMessage &message) { log.add(message); });

    expect(detector.start(DartDetector::MissingCameras::WaitFor), "starts without the missing camera");
    expect(waitUntil([&] { return log.get().size() == 1; }), "that is reported");
    const auto problem = detector.getProblem();
    expect(problem && problem->getType() == common::DeviceMessageType::Problem && problem->getErrorCode() == 1
               && problem->getErrorMessage().find("cam2") != std::string::npos,
           "as a lasting problem");
    expect(waitUntil([&] { return detector.getCameras().getStats(0).frames > 10; }), "the other one works");
    two.second->available = true;
    expect(waitUntil([&] { return detector.getCameras().getStats(1).frames > 10; }), "the missing one is added later");
    detector.stop();
}

} // namespace

int main()
{
    testDiscovery();
    testCamerasRunInParallel();
    testLostCameraRecovers();
    testStopWhileCameraIsLost();
    testDetectorReportsCameras();
    testDetectorWaitsForCameras();
    return reportResult();
}

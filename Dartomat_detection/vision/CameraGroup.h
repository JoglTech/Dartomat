#ifndef DARTOMAT_DETECTION_VISION_CAMERAGROUP_H
#define DARTOMAT_DETECTION_VISION_CAMERAGROUP_H

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "vision/CameraSource.h"

namespace dartomat::detection {

struct CameraStats
{
    std::uint64_t frames = 0;
    std::uint64_t bytes = 0;
    std::chrono::microseconds firstTimestamp { 0 };
    std::chrono::microseconds lastTimestamp { 0 };

    double getFramesPerSecond() const;
};

// Reads several cameras at the same time, one thread each. A camera that
// fails is reopened until it works again; the others carry on meanwhile.
class CameraGroup
{
public:
    // Both are called on the camera's thread, i.e. from several threads at
    // once, and hold up that camera until they return.
    using FrameHandler = std::function<void(std::size_t camera, const Frame &frame)>;
    using StatusHandler = std::function<void(std::size_t camera, bool working)>;

    explicit CameraGroup(std::vector<std::unique_ptr<CameraSource>> cameras,
                         std::chrono::milliseconds retryInterval = std::chrono::seconds(1));
    ~CameraGroup();

    // Set before start().
    void setFrameHandler(FrameHandler handler);
    void setStatusHandler(StatusHandler handler);

    std::size_t getCameraCount() const;
    std::string getCameraName(std::size_t camera) const;

    // Opens all cameras and returns the ones that failed.
    std::vector<std::size_t> open();
    void start();
    // Waits for the threads and closes the cameras.
    void stop();

    // True once every camera is a recording that was played to its end.
    bool isFinished() const;

    CameraStats getStats(std::size_t camera) const;
    Frame getLatestFrame(std::size_t camera) const;

private:
    struct Channel
    {
        std::unique_ptr<CameraSource> source;
        std::thread thread;
        mutable std::mutex mutex; // guards stats and latestFrame
        CameraStats stats;
        Frame latestFrame;
    };

    void run(std::size_t camera);
    // Returns false if the group is stopping.
    bool waitForRetry();

    std::vector<std::unique_ptr<Channel>> mChannels;
    std::chrono::milliseconds mRetryInterval;
    FrameHandler mFrameHandler;
    StatusHandler mStatusHandler;
    std::atomic<bool> mStopping;
    std::atomic<std::size_t> mRunningThreads;
    std::mutex mStopMutex;
    std::condition_variable mStopCondition;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_CAMERAGROUP_H

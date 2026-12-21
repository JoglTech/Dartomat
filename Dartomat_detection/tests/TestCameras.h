#ifndef DARTOMAT_DETECTION_TESTS_TESTCAMERAS_H
#define DARTOMAT_DETECTION_TESTS_TESTCAMERAS_H

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <thread>

#include "vision/CameraSource.h"

// Lets a test control a FakeCamera that a CameraGroup owns.
struct FakeCameraControl
{
    std::atomic<bool> available { true };
    std::atomic<int> opened { 0 };
};

// Delivers small numbered frames every millisecond while available.
class FakeCamera : public dartomat::detection::CameraSource
{
public:
    FakeCamera(std::string name, std::shared_ptr<FakeCameraControl> control)
        : mName(std::move(name))
        , mControl(std::move(control))
    {
    }

    std::string getName() const override { return mName; }
    bool open() override
    {
        mOpen = mControl->available;
        mControl->opened += mOpen;
        return mOpen;
    }
    void close() override { mOpen = false; }
    bool read(dartomat::detection::Frame &frame) override
    {
        if (!mOpen || !mControl->available) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        ++mCount;
        frame.jpeg.assign(10, static_cast<unsigned char>(mCount));
        frame.timestamp = std::chrono::milliseconds(mCount * 10); // pretends 100 fps
        return true;
    }

private:
    std::string mName;
    std::shared_ptr<FakeCameraControl> mControl;
    bool mOpen = false;
    int mCount = 0;
};

inline bool waitUntil(const std::function<bool()> &condition, int timeoutMs = 3000)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    return true;
}

#endif // DARTOMAT_DETECTION_TESTS_TESTCAMERAS_H

#ifndef DARTOMAT_DETECTION_TESTS_TESTCAMERAS_H
#define DARTOMAT_DETECTION_TESTS_TESTCAMERAS_H

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <opencv2/imgcodecs.hpp>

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

// Shows a picture that the test can change.
class PictureCamera : public dartomat::detection::CameraSource
{
public:
    struct Control
    {
        std::mutex mutex;
        std::vector<unsigned char> jpeg;
        std::atomic<bool> available { true };

        void show(const std::vector<unsigned char> &encoded)
        {
            const std::lock_guard lock(mutex);
            jpeg = encoded;
        }
        void show(const cv::Mat &picture)
        {
            std::vector<unsigned char> encoded;
            cv::imencode(".jpg", picture, encoded, { cv::IMWRITE_JPEG_QUALITY, 95 });
            show(encoded);
        }
    };

    explicit PictureCamera(std::shared_ptr<Control> control, std::string name = "cam")
        : mControl(std::move(control))
        , mName(std::move(name))
    {
    }
    std::string getName() const override { return mName; }
    bool open() override { return mControl->available; }
    void close() override { }
    bool read(dartomat::detection::Frame &frame) override
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
        const std::lock_guard lock(mControl->mutex);
        frame.jpeg = mControl->jpeg;
        frame.timestamp = std::chrono::milliseconds(++mCount * 5);
        return mControl->available;
    }

private:
    std::shared_ptr<Control> mControl;
    std::string mName;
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

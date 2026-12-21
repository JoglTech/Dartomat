#include "calibration/AutoCalibration.h"

#include <algorithm>
#include <utility>

namespace dartomat::detection {

AutoCalibration::AutoCalibration(const CameraGroup &cameras, std::chrono::milliseconds retryInterval)
    : mCameras(cameras)
    , mRetryInterval(retryInterval)
    , mStates(cameras.getCameraCount())
    , mStopping(false)
{
}

AutoCalibration::~AutoCalibration()
{
    stop();
}

void AutoCalibration::setResultHandler(ResultHandler handler)
{
    mResultHandler = std::move(handler);
}

void AutoCalibration::start()
{
    stop();
    {
        const std::lock_guard lock(mMutex);
        mStates.assign(mCameras.getCameraCount(), {});
        mStopping = false;
    }
    mThread = std::thread([this] { run(); });
}

void AutoCalibration::stop()
{
    {
        const std::lock_guard lock(mMutex);
        mStopping = true;
    }
    mCondition.notify_all();
    if (mThread.joinable()) {
        mThread.join();
    }
}

void AutoCalibration::recalibrate(std::size_t camera)
{
    const auto lastPicture = mCameras.getLatestFrame(camera).timestamp;
    {
        const std::lock_guard lock(mMutex);
        State &state = mStates[camera];
        state.calibration.reset();
        state.usedPicture = lastPicture;
        ++state.request;
    }
    mCondition.notify_all();
}

std::optional<CameraCalibration> AutoCalibration::getCalibration(std::size_t camera) const
{
    const std::lock_guard lock(mMutex);
    return mStates[camera].calibration;
}

bool AutoCalibration::isComplete() const
{
    const std::lock_guard lock(mMutex);
    return isCompleteLocked();
}

bool AutoCalibration::isCompleteLocked() const
{
    return std::all_of(mStates.begin(), mStates.end(),
                       [](const State &state) { return state.calibration.has_value(); });
}

void AutoCalibration::run()
{
    // The first pictures arrive within a moment, so look often at first.
    constexpr auto kPictureInterval = std::chrono::milliseconds(50);
    for (;;) {
        bool waitingForPictures = false;
        for (std::size_t camera = 0; camera < mCameras.getCameraCount(); ++camera) {
            calibrate(camera);
            const std::lock_guard lock(mMutex);
            if (mStopping) {
                return;
            }
            waitingForPictures = waitingForPictures || !mStates[camera].usedPicture;
        }

        std::unique_lock lock(mMutex);
        mCondition.wait(lock, [this] { return mStopping || !isCompleteLocked(); });
        const auto pause = waitingForPictures ? std::min(mRetryInterval, kPictureInterval) : mRetryInterval;
        if (mCondition.wait_for(lock, pause, [this] { return mStopping; })) {
            return;
        }
    }
}

void AutoCalibration::calibrate(std::size_t camera)
{
    const Frame frame = mCameras.getLatestFrame(camera);
    if (frame.jpeg.empty()) {
        return;
    }
    int request = 0;
    {
        const std::lock_guard lock(mMutex);
        State &state = mStates[camera];
        if (mStopping || state.calibration || state.usedPicture == frame.timestamp) {
            return;
        }
        state.usedPicture = frame.timestamp;
        request = state.request;
    }
    const cv::Mat picture = decodeFrame(frame);
    if (picture.empty()) {
        return; // damaged in transit, the next one will do
    }

    const CalibrationResult result = calibrateCamera(picture);
    {
        const std::lock_guard lock(mMutex);
        if (mStates[camera].request != request) {
            return; // outdated by now
        }
        mStates[camera].calibration = result.calibration;
    }
    if (mResultHandler) {
        mResultHandler(camera, result);
    }
}

} // namespace dartomat::detection

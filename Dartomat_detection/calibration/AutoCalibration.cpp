#include "calibration/AutoCalibration.h"

#include <algorithm>
#include <utility>

#include <opencv2/core.hpp>

namespace dartomat::detection {

namespace {

// Somebody may be standing in front of the board.
constexpr int kMaxChecks = 8;
// Two calibrations of the same view differ by up to 1 pixel (of 1280x720).
constexpr double kMovedPixels = 2.5;

// How far apart the models see the board's edge at most, in pixels of a
// 1280x720 picture (see getPixelScale()).
double findShift(const CameraModel &first, const CameraModel &second)
{
    double shift = 0;
    for (int angle = 0; angle < 360; angle += 30) {
        const common::BoardPosition position = common::boardPositionAt(common::kDoubleOuterRadius, angle);
        shift = std::max(shift, cv::norm(first.project(position) - second.project(position)));
    }
    return shift / getPixelScale(first.pictureSize);
}

} // namespace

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
        state.candidate.reset();
        state.checksLeft = 0;
        state.usedPicture = lastPicture;
        ++state.request;
    }
    mCondition.notify_all();
}

void AutoCalibration::verify()
{
    for (std::size_t camera = 0; camera < mCameras.getCameraCount(); ++camera) {
        const auto lastPicture = mCameras.getLatestFrame(camera).timestamp;
        const std::lock_guard lock(mMutex);
        State &state = mStates[camera];
        if (state.calibration) {
            state.checksLeft = kMaxChecks;
            state.candidate.reset();
            state.usedPicture = lastPicture;
            ++state.request; // a check of an older picture no longer counts
        }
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

bool AutoCalibration::isIdleLocked() const
{
    return isCompleteLocked()
        && std::all_of(mStates.begin(), mStates.end(), [](const State &state) { return state.checksLeft == 0; });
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
        mCondition.wait(lock, [this] { return mStopping || !isIdleLocked(); });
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
        if (mStopping || (state.calibration && state.checksLeft == 0) || state.usedPicture == frame.timestamp) {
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
    bool checking = false;
    {
        const std::lock_guard lock(mMutex);
        if (mStates[camera].request != request) {
            return; // outdated by now
        }
        if (mStates[camera].calibration) {
            checking = true;
        } else {
            mStates[camera].calibration = result.calibration;
        }
    }
    if (checking) {
        check(camera, result);
        return;
    }
    if (mResultHandler) {
        mResultHandler(camera, result);
    }
}

void AutoCalibration::check(std::size_t camera, const CalibrationResult &result)
{
    {
        const std::lock_guard lock(mMutex);
        State &state = mStates[camera];
        if (!state.calibration || state.checksLeft == 0) {
            return; // recalibrate() was faster
        }
        --state.checksLeft;
        if (!result.calibration) {
            return;
        }
        const CameraModel &model = result.calibration->model;
        if (findShift(state.calibration->model, model) < kMovedPixels) {
            state.checksLeft = 0;
            state.candidate.reset();
            return;
        }
        if (!state.candidate || findShift(state.candidate->model, model) >= kMovedPixels) {
            state.candidate = result.calibration;
            return;
        }
        state.calibration = result.calibration;
        state.checksLeft = 0;
        state.candidate.reset();
    }
    if (mResultHandler) {
        CalibrationResult replaced = result;
        replaced.moved = true;
        mResultHandler(camera, replaced);
    }
}

} // namespace dartomat::detection

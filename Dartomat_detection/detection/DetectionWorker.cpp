#include "detection/DetectionWorker.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace dartomat::detection {

namespace {

// About a second. Evaluating a dart takes a fraction of that, and what is
// left out afterwards is only a board at rest.
constexpr std::size_t kMaxWaitingFrames = 30;
// Don't wait longer than this for a camera that is late.
constexpr auto kMaxDelay = std::chrono::milliseconds(100);

} // namespace

DetectionWorker::DetectionWorker(std::size_t cameraCount)
    : mWatcher(cameraCount)
    , mInputs(cameraCount)
    , mStopping(false)
{
}

DetectionWorker::~DetectionWorker()
{
    stop();
}

void DetectionWorker::setEventHandler(BoardWatcher::EventHandler handler)
{
    mWatcher.setEventHandler(std::move(handler));
}

void DetectionWorker::start()
{
    stop();
    {
        const std::lock_guard lock(mMutex);
        for (Input &input : mInputs) {
            input = Input();
            input.modelChanged = true;
        }
        mStopping = false;
    }
    mThread = std::thread([this] { run(); });
}

void DetectionWorker::stop()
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

void DetectionWorker::setModel(std::size_t camera, const std::optional<CameraModel> &model)
{
    const std::lock_guard lock(mMutex);
    Input &input = mInputs.at(camera);
    input.model = model;
    input.modelChanged = true;
    input.active = model.has_value();
    input.frames.clear();
    mCondition.notify_all();
}

void DetectionWorker::addFrame(std::size_t camera, const Frame &frame)
{
    const std::lock_guard lock(mMutex);
    Input &input = mInputs.at(camera);
    if (!input.active || mStopping) {
        return;
    }
    input.frames.push_back(frame);
    if (input.frames.size() > kMaxWaitingFrames) {
        input.frames.pop_front();
    }
    mCondition.notify_all();
}

std::optional<std::size_t> DetectionWorker::findNext(bool waited) const
{
    std::optional<std::size_t> earliest;
    for (std::size_t i = 0; i < mInputs.size(); ++i) {
        if (!mInputs[i].active) {
            continue;
        }
        if (mInputs[i].frames.empty()) {
            if (!waited) {
                return std::nullopt; // it may still deliver an earlier one
            }
            continue;
        }
        if (!earliest || mInputs[i].frames.front().timestamp < mInputs[*earliest].frames.front().timestamp) {
            earliest = i;
        }
    }
    return earliest;
}

void DetectionWorker::run()
{
    std::unique_lock lock(mMutex);
    while (!mStopping) {
        const auto isReady = [this] { return mStopping || findNext(false).has_value(); };
        const bool inOrder = mCondition.wait_for(lock, kMaxDelay, isReady);
        if (mStopping) {
            return;
        }

        std::vector<std::pair<std::size_t, std::optional<CameraModel>>> changedModels;
        for (std::size_t i = 0; i < mInputs.size(); ++i) {
            if (std::exchange(mInputs[i].modelChanged, false)) {
                changedModels.emplace_back(i, mInputs[i].model);
            }
        }
        const auto next = findNext(!inOrder);
        Frame frame;
        if (next) {
            frame = std::move(mInputs[*next].frames.front());
            mInputs[*next].frames.pop_front();
        }

        lock.unlock();
        for (const auto &[camera, model] : changedModels) {
            mWatcher.setModel(camera, model);
        }
        if (next) {
            mWatcher.addFrame(*next, frame);
        }
        lock.lock();
    }
}

} // namespace dartomat::detection

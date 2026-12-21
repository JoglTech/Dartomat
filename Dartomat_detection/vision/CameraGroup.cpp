#include "vision/CameraGroup.h"

#include <utility>

namespace dartomat::detection {

double CameraStats::getFramesPerSecond() const
{
    const double seconds = std::chrono::duration<double>(lastTimestamp - firstTimestamp).count();
    return frames > 1 && seconds > 0 ? static_cast<double>(frames - 1) / seconds : 0;
}

CameraGroup::CameraGroup(std::vector<std::unique_ptr<CameraSource>> cameras, std::chrono::milliseconds retryInterval)
    : mRetryInterval(retryInterval)
    , mStopping(false)
    , mRunningThreads(0)
{
    for (auto &camera : cameras) {
        auto channel = std::make_unique<Channel>();
        channel->source = std::move(camera);
        mChannels.push_back(std::move(channel));
    }
}

CameraGroup::~CameraGroup()
{
    stop();
}

void CameraGroup::setFrameHandler(FrameHandler handler)
{
    mFrameHandler = std::move(handler);
}

void CameraGroup::setStatusHandler(StatusHandler handler)
{
    mStatusHandler = std::move(handler);
}

std::size_t CameraGroup::getCameraCount() const
{
    return mChannels.size();
}

std::string CameraGroup::getCameraName(std::size_t camera) const
{
    return mChannels.at(camera)->source->getName();
}

std::vector<std::size_t> CameraGroup::open()
{
    std::vector<std::size_t> failed;
    for (std::size_t i = 0; i < mChannels.size(); ++i) {
        if (!mChannels[i]->source->open()) {
            failed.push_back(i);
        }
    }
    return failed;
}

void CameraGroup::start()
{
    mStopping = false;
    mRunningThreads = mChannels.size();
    for (std::size_t i = 0; i < mChannels.size(); ++i) {
        mChannels[i]->stats = CameraStats();
        mChannels[i]->latestFrame = Frame();
        mChannels[i]->thread = std::thread(&CameraGroup::run, this, i);
    }
}

void CameraGroup::stop()
{
    {
        const std::lock_guard lock(mStopMutex);
        mStopping = true;
    }
    mStopCondition.notify_all();
    for (auto &channel : mChannels) {
        if (channel->thread.joinable()) {
            channel->thread.join();
        }
        channel->source->close();
    }
}

bool CameraGroup::isFinished() const
{
    return mRunningThreads == 0;
}

CameraStats CameraGroup::getStats(std::size_t camera) const
{
    const Channel &channel = *mChannels.at(camera);
    const std::lock_guard lock(channel.mutex);
    return channel.stats;
}

Frame CameraGroup::getLatestFrame(std::size_t camera) const
{
    const Channel &channel = *mChannels.at(camera);
    const std::lock_guard lock(channel.mutex);
    return channel.latestFrame;
}

void CameraGroup::run(std::size_t camera)
{
    Channel &channel = *mChannels[camera];
    bool working = true;

    while (!mStopping) {
        Frame frame;
        if (channel.source->read(frame)) {
            if (!working) {
                working = true;
                if (mStatusHandler) {
                    mStatusHandler(camera, true);
                }
            }
            if (mFrameHandler) {
                mFrameHandler(camera, frame);
            }
            const std::lock_guard lock(channel.mutex);
            if (channel.stats.frames == 0) {
                channel.stats.firstTimestamp = frame.timestamp;
            }
            channel.stats.lastTimestamp = frame.timestamp;
            ++channel.stats.frames;
            channel.stats.bytes += frame.jpeg.size();
            channel.latestFrame = std::move(frame);
            continue;
        }

        if (channel.source->isFinished()) {
            break;
        }
        if (working) {
            working = false;
            if (mStatusHandler) {
                mStatusHandler(camera, false);
            }
        }
        channel.source->close();
        while (waitForRetry() && !channel.source->open()) { }
    }
    --mRunningThreads;
}

bool CameraGroup::waitForRetry()
{
    std::unique_lock lock(mStopMutex);
    return !mStopCondition.wait_for(lock, mRetryInterval, [this] { return mStopping.load(); });
}

} // namespace dartomat::detection

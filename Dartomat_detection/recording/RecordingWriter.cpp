#include "recording/RecordingWriter.h"

#include <system_error>

#include <opencv2/core.hpp>

#include "protocol/DartomatProtocol.h"
#include "recording/Recording.h"

namespace dartomat::detection {

namespace {

constexpr int kFramesBetweenDiskChecks = 100;

std::chrono::microseconds now()
{
    return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch());
}

} // namespace

RecordingWriter::RecordingWriter()
    : mStartTime(0)
    , mOpen(false)
    , mWrittenBytes(0)
    , mDroppedFrames(0)
{
}

RecordingWriter::~RecordingWriter()
{
    close();
}

bool RecordingWriter::open(const std::filesystem::path &folder, const CaptureConfig &capture,
                           const std::vector<std::string> &cameraNames, std::string &error)
{
    close();

    const std::filesystem::path metadataPath = folder / "recording.json";
    std::error_code fileError;
    if (std::filesystem::exists(metadataPath, fileError)) {
        error = folder.string() + " already holds a recording";
        return false;
    }
    std::filesystem::create_directories(folder, fileError);

    std::vector<CameraFiles> files(cameraNames.size());
    for (std::size_t i = 0; i < files.size(); ++i) {
        files[i].video.open(recordingVideoPath(folder, i), std::ios::binary | std::ios::trunc);
        files[i].index.open(recordingIndexPath(folder, i), std::ios::trunc);
        if (!files[i].video || !files[i].index) {
            error = "cannot write to " + folder.string();
            return false;
        }
        files[i].index << "offset,size,timestampUs\n";
    }

    cv::FileStorage metadata(metadataPath.string(), cv::FileStorage::WRITE | cv::FileStorage::FORMAT_JSON);
    if (!metadata.isOpened()) {
        error = "cannot write " + metadataPath.string();
        return false;
    }
    metadata << "version" << kRecordingVersion;
    metadata << "width" << capture.width << "height" << capture.height;
    metadata << "framesPerSecond" << capture.framesPerSecond;
    metadata << "exposure" << capture.exposure << "whiteBalance" << capture.whiteBalance;
    metadata << "cameras" << cameraNames;
    metadata.release();

    mFolder = folder;
    mFiles = std::move(files);
    mDarts.clear();
    mStartTime = now();
    {
        const std::lock_guard lock(mMutex);
        mQueue.clear();
        mWrittenBytes = 0;
        mDroppedFrames = 0;
        mError.clear();
        mOpen = true;
    }
    mThread = std::thread(&RecordingWriter::run, this);
    return true;
}

void RecordingWriter::close()
{
    {
        const std::lock_guard lock(mMutex);
        mOpen = false;
    }
    mCondition.notify_all();
    if (mThread.joinable()) {
        mThread.join();
    }
    mFiles.clear();
}

void RecordingWriter::addFrame(std::size_t camera, const Frame &frame)
{
    if (frame.timestamp < mStartTime) {
        return;
    }
    {
        const std::lock_guard lock(mMutex);
        if (!mOpen || !mError.empty()) {
            return;
        }
        if (mQueue.size() >= kMaxQueuedFrames) {
            ++mDroppedFrames;
            return;
        }
        mQueue.push_back({ camera, frame });
    }
    mCondition.notify_one();
}

void RecordingWriter::addDart(const common::DeviceMessage &message)
{
    mDarts.push_back(std::to_string(getElapsed().count()) + "," + common::DartomatProtocol().encode(message));
    if (!saveDarts()) {
        setError("cannot write darts.csv");
    }
}

bool RecordingWriter::removeLastDart()
{
    if (mDarts.empty()) {
        return false;
    }
    mDarts.pop_back();
    if (!saveDarts()) {
        setError("cannot write darts.csv");
    }
    return true;
}

std::uint64_t RecordingWriter::getWrittenBytes() const
{
    const std::lock_guard lock(mMutex);
    return mWrittenBytes;
}

std::uint64_t RecordingWriter::getDroppedFrames() const
{
    const std::lock_guard lock(mMutex);
    return mDroppedFrames;
}

std::string RecordingWriter::getError() const
{
    const std::lock_guard lock(mMutex);
    return mError;
}

void RecordingWriter::run()
{
    int framesUntilDiskCheck = 0;
    while (true) {
        QueuedFrame queued;
        {
            std::unique_lock lock(mMutex);
            mCondition.wait(lock, [this] { return !mQueue.empty() || !mOpen; });
            if (mQueue.empty()) {
                return; // closed, and everything is written
            }
            queued = std::move(mQueue.front());
            mQueue.pop_front();
            if (!mError.empty()) {
                continue; // empty the queue without writing
            }
        }

        if (framesUntilDiskCheck-- == 0) {
            framesUntilDiskCheck = kFramesBetweenDiskChecks;
            std::error_code error;
            const auto space = std::filesystem::space(mFolder, error);
            if (!error && space.available < kMinFreeBytes) {
                setError("the disk is almost full");
                continue;
            }
        }
        write(queued);
    }
}

void RecordingWriter::write(const QueuedFrame &queued)
{
    CameraFiles &files = mFiles.at(queued.camera);
    const auto &jpeg = queued.frame.jpeg;

    // Picture first, then its index line: whatever the index lists exists.
    files.video.write(reinterpret_cast<const char *>(jpeg.data()), static_cast<std::streamsize>(jpeg.size()));
    files.video.flush();
    files.index << files.offset << ',' << jpeg.size() << ',' << (queued.frame.timestamp - mStartTime).count() << '\n';
    files.index.flush();
    if (!files.video || !files.index) {
        setError("cannot write to " + mFolder.string());
        return;
    }
    files.offset += jpeg.size();

    const std::lock_guard lock(mMutex);
    mWrittenBytes += jpeg.size();
}

bool RecordingWriter::saveDarts()
{
    std::ofstream file(mFolder / "darts.csv", std::ios::trunc);
    file << "timestampUs,message\n";
    for (const std::string &line : mDarts) {
        file << line << '\n';
    }
    file.flush();
    return static_cast<bool>(file);
}

void RecordingWriter::setError(const std::string &error)
{
    const std::lock_guard lock(mMutex);
    if (mError.empty()) {
        mError = error;
    }
}

std::chrono::microseconds RecordingWriter::getElapsed() const
{
    return now() - mStartTime;
}

} // namespace dartomat::detection

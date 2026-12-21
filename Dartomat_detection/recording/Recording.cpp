#include "recording/Recording.h"

#include <fstream>
#include <sstream>
#include <system_error>
#include <thread>
#include <utility>

#include <opencv2/core.hpp>

#include "protocol/DartomatProtocol.h"

namespace dartomat::detection {

namespace {

class ReplayCamera : public CameraSource
{
public:
    ReplayCamera(std::string name, std::filesystem::path videoPath, std::vector<RecordedFrameEntry> frames,
                 ReplaySpeed speed)
        : mName(std::move(name))
        , mVideoPath(std::move(videoPath))
        , mFrames(std::move(frames))
        , mSpeed(speed)
        , mNext(0)
    {
    }

    std::string getName() const override { return mName; }

    bool open() override
    {
        close();
        mVideo.open(mVideoPath, std::ios::binary);
        mNext = 0;
        return mVideo.is_open();
    }

    void close() override
    {
        mVideo.close();
        mVideo.clear();
    }

    bool read(Frame &frame) override
    {
        if (isFinished() || !mVideo.is_open()) {
            return false;
        }
        const RecordedFrameEntry &entry = mFrames[mNext];
        if (mSpeed == ReplaySpeed::RealTime) {
            // The threads of all cameras start within a moment of each
            // other, so each can keep time on its own.
            if (mNext == 0) {
                mStartTime = std::chrono::steady_clock::now();
            }
            std::this_thread::sleep_until(mStartTime + entry.timestamp);
        }

        frame.jpeg.resize(entry.size);
        frame.timestamp = entry.timestamp;
        mVideo.seekg(static_cast<std::streamoff>(entry.offset));
        mVideo.read(reinterpret_cast<char *>(frame.jpeg.data()), static_cast<std::streamsize>(entry.size));
        if (!mVideo) {
            return false;
        }
        ++mNext;
        return true;
    }

    bool isFinished() const override { return mNext >= mFrames.size(); }

private:
    std::string mName;
    std::filesystem::path mVideoPath;
    std::vector<RecordedFrameEntry> mFrames;
    ReplaySpeed mSpeed;
    std::size_t mNext;
    std::ifstream mVideo;
    std::chrono::steady_clock::time_point mStartTime;
};

bool readIndex(const std::filesystem::path &folder, std::size_t camera, std::vector<RecordedFrameEntry> &frames)
{
    std::ifstream file(recordingIndexPath(folder, camera));
    std::error_code error;
    const std::uintmax_t videoSize = std::filesystem::file_size(recordingVideoPath(folder, camera), error);
    if (!file || error) {
        return false;
    }

    std::string line;
    std::getline(file, line); // header
    while (std::getline(file, line)) {
        std::istringstream stream(line);
        RecordedFrameEntry entry;
        char comma = 0;
        std::int64_t timestamp = 0;
        // A last line without its newline may have lost digits.
        if (file.eof() || !(stream >> entry.offset >> comma >> entry.size >> comma >> timestamp)
            || entry.offset + entry.size > videoSize) {
            break;
        }
        entry.timestamp = std::chrono::microseconds(timestamp);
        frames.push_back(entry);
    }
    return true;
}

bool readDarts(const std::filesystem::path &folder, std::vector<RecordedDart> &darts, std::string &error)
{
    std::ifstream file(folder / "darts.csv");
    if (!file) {
        return true; // nothing was noted
    }
    const common::DartomatProtocol protocol;
    std::string line;
    std::getline(file, line); // header
    while (std::getline(file, line)) {
        std::istringstream stream(line);
        std::int64_t timestamp = 0;
        char comma = 0;
        std::string text;
        stream >> timestamp >> comma;
        std::getline(stream, text);
        const auto message = protocol.decode(text);
        if (comma != ',' || !message) {
            // Wrong notes would falsify every measurement, so don't guess.
            error = "darts.csv: can't read \"" + line + "\"";
            return false;
        }
        darts.push_back({ std::chrono::microseconds(timestamp), *message });
    }
    return true;
}

} // namespace

std::filesystem::path recordingVideoPath(const std::filesystem::path &folder, std::size_t camera)
{
    return folder / ("camera" + std::to_string(camera + 1) + ".mjpeg");
}

std::filesystem::path recordingIndexPath(const std::filesystem::path &folder, std::size_t camera)
{
    return folder / ("camera" + std::to_string(camera + 1) + ".csv");
}

bool loadRecording(const std::filesystem::path &folder, Recording &recording, std::string &error)
{
    const std::filesystem::path metadataPath = folder / "recording.json";
    std::error_code fileError;
    if (!std::filesystem::exists(metadataPath, fileError)) {
        error = "no recording in " + folder.string();
        return false;
    }

    Recording loaded;
    loaded.folder = folder;
    int version = 0;
    try {
        const cv::FileStorage metadata(metadataPath.string(), cv::FileStorage::READ | cv::FileStorage::FORMAT_JSON);
        metadata["version"] >> version;
        metadata["width"] >> loaded.capture.width;
        metadata["height"] >> loaded.capture.height;
        metadata["framesPerSecond"] >> loaded.capture.framesPerSecond;
        metadata["exposure"] >> loaded.capture.exposure;
        metadata["whiteBalance"] >> loaded.capture.whiteBalance;
        metadata["cameras"] >> loaded.cameraNames;
    } catch (const cv::Exception &) {
        error = metadataPath.string() + " is damaged";
        return false;
    }
    if (version != kRecordingVersion) {
        error = "recording format " + std::to_string(version) + " is not supported";
        return false;
    }

    loaded.frames.resize(loaded.cameraNames.size());
    for (std::size_t i = 0; i < loaded.cameraNames.size(); ++i) {
        if (!readIndex(folder, i, loaded.frames[i])) {
            error = "files of camera \"" + loaded.cameraNames[i] + "\" are missing";
            return false;
        }
    }
    if (!readDarts(folder, loaded.darts, error)) {
        return false;
    }
    recording = std::move(loaded);
    return true;
}

std::vector<std::unique_ptr<CameraSource>> createReplayCameras(const Recording &recording, ReplaySpeed speed)
{
    std::vector<std::unique_ptr<CameraSource>> cameras;
    for (std::size_t i = 0; i < recording.cameraNames.size(); ++i) {
        cameras.push_back(std::make_unique<ReplayCamera>(
            recording.cameraNames[i], recordingVideoPath(recording.folder, i), recording.frames[i], speed));
    }
    return cameras;
}

} // namespace dartomat::detection

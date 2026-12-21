#ifndef DARTOMAT_DETECTION_RECORDING_RECORDINGWRITER_H
#define DARTOMAT_DETECTION_RECORDING_RECORDINGWRITER_H

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "config/DetectorConfig.h"
#include "protocol/DeviceMessage.h"
#include "vision/Frame.h"

namespace dartomat::detection {

// Saves the frames of several cameras, plus what was really thrown, into a
// folder (format: see Recording.h). The disk work happens on a thread of
// its own, so a slow SD card doesn't hold up the cameras.
class RecordingWriter
{
public:
    // Frames waiting for the disk, about 3 seconds of three cameras.
    static constexpr std::size_t kMaxQueuedFrames = 300;
    // Recording stops before the disk is full.
    static constexpr std::uintmax_t kMinFreeBytes = 500ull * 1024 * 1024;

    RecordingWriter();
    ~RecordingWriter();

    // Creates the folder. Fails if it already holds a recording.
    bool open(const std::filesystem::path &folder, const CaptureConfig &capture,
              const std::vector<std::string> &cameraNames, std::string &error);
    // Writes out everything that's still queued.
    void close();

    // Callable from any thread. Frames taken before open() are ignored.
    void addFrame(std::size_t camera, const Frame &frame);

    // Notes what was thrown (or that the darts were pulled), for measuring
    // the detection against later on.
    void addDart(const common::DeviceMessage &message);
    // Takes back the last note; false if there is none.
    bool removeLastDart();

    std::uint64_t getWrittenBytes() const;
    std::uint64_t getDroppedFrames() const;
    // Empty as long as all is well (e.g. disk full).
    std::string getError() const;

private:
    struct QueuedFrame
    {
        std::size_t camera;
        Frame frame;
    };
    struct CameraFiles
    {
        std::ofstream video;
        std::ofstream index;
        std::uint64_t offset = 0;
    };

    void run();
    void write(const QueuedFrame &queued);
    bool saveDarts();
    void setError(const std::string &error);
    std::chrono::microseconds getElapsed() const;

    std::filesystem::path mFolder;
    std::chrono::microseconds mStartTime;
    std::vector<CameraFiles> mFiles; // used by the writer thread only
    std::vector<std::string> mDarts;

    std::thread mThread;
    mutable std::mutex mMutex; // guards everything below
    std::condition_variable mCondition;
    std::deque<QueuedFrame> mQueue;
    bool mOpen;
    std::uint64_t mWrittenBytes;
    std::uint64_t mDroppedFrames;
    std::string mError;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_RECORDING_RECORDINGWRITER_H

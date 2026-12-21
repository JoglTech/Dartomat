#ifndef DARTOMAT_DETECTION_DETECTION_DETECTIONWORKER_H
#define DARTOMAT_DETECTION_DETECTION_DETECTIONWORKER_H

#include <condition_variable>
#include <cstddef>
#include <deque>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "detection/BoardWatcher.h"

namespace dartomat::detection {

// Runs a BoardWatcher on its own thread, so that the cameras never wait for
// it. Puts the frames of the cameras in order before passing them on.
class DetectionWorker
{
public:
    explicit DetectionWorker(std::size_t cameraCount);
    ~DetectionWorker();

    // Set before start(). Called on the worker's thread.
    void setEventHandler(BoardWatcher::EventHandler handler);

    void start();
    void stop();

    // All of these can be called from any thread.
    // Frames of cameras without a model are ignored; removing the model also
    // keeps the others from waiting for a camera that is gone.
    void setModel(std::size_t camera, const std::optional<CameraModel> &model);
    void addFrame(std::size_t camera, const Frame &frame);

private:
    struct Input
    {
        std::deque<Frame> frames;
        bool active = false; // has a model
        bool modelChanged = false;
        std::optional<CameraModel> model;
    };

    void run();
    // The camera whose next frame is due; nothing if there is none yet.
    std::optional<std::size_t> findNext(bool waited) const;

    BoardWatcher mWatcher; // only used by the thread while it runs
    std::mutex mMutex; // guards everything below except the thread
    std::condition_variable mCondition;
    std::vector<Input> mInputs;
    bool mStopping;
    std::thread mThread;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_DETECTIONWORKER_H

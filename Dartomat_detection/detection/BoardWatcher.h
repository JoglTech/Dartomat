#ifndef DARTOMAT_DETECTION_DETECTION_BOARDWATCHER_H
#define DARTOMAT_DETECTION_DETECTION_BOARDWATCHER_H

#include <chrono>
#include <cstddef>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "detection/DartFinder.h"
#include "protocol/DeviceMessage.h"
#include "vision/Frame.h"

namespace dartomat::detection {

enum class BoardEventType
{
    Dart, // one more dart in the board
    DartRemoved, // a single one was pulled out, others remain
    Takeout, // the board is empty again
    Unclear // something changed for good that isn't a dart
};

struct BoardEvent
{
    BoardEventType type;
    std::chrono::microseconds timestamp { 0 }; // when it had come to rest
    FoundDart dart; // for Dart and DartRemoved
    std::string problem; // for Unclear: why it isn't a dart
    std::vector<DartView> views; // what it was concluded from, except for Takeout
};

// What the app is told about a dart.
common::DeviceMessage toHitMessage(const FoundDart &dart);

// Follows what happens on the board: waits until something moves and is at
// rest again, then compares the pictures with those from before. Something
// that only passes by, like a dart bouncing off, leaves no trace.
//
// Not thread-safe; feed it the frames of all cameras in the order they were
// taken. Works as soon as two cameras have a model.
class BoardWatcher
{
public:
    using EventHandler = std::function<void(const BoardEvent &)>;

    explicit BoardWatcher(std::size_t cameraCount);

    void setEventHandler(EventHandler handler);

    // Without a model the camera is ignored. Either way the board as it is
    // next counts as empty.
    void setModel(std::size_t camera, const std::optional<CameraModel> &model);

    void addFrame(std::size_t camera, const Frame &frame);

private:
    struct Camera
    {
        std::optional<CameraModel> model;
        cv::Mat1b surface; // the board itself; behind it, the light may change
        cv::Mat1b dartSpace;
        cv::Mat1b smallDartSpace;
        std::deque<cv::Mat1b> smallPictures; // the last few, to notice movement
        std::deque<Frame> restingFrames; // the last few since the last movement
        std::chrono::microseconds lastMovement { 0 };
        cv::Mat before; // the board as last understood
        cv::Mat empty; // the board without darts
    };

    void forgetPictures();
    bool isAtRest() const;
    void evaluate(std::chrono::microseconds now);
    void emitEvent(BoardEvent event);

    EventHandler mEventHandler;
    std::vector<Camera> mCameras;
    bool mMoved; // something may have changed since the last evaluation
    bool mOccupied; // not empty since the last takeout
    std::chrono::microseconds mNextEvaluation;
    std::optional<std::chrono::microseconds> mUnclearSince;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_BOARDWATCHER_H

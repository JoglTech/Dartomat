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
    DartRemoved, // a single one is gone, others remain
    DartsRemoved, // several at once are gone, others remain
    Takeout, // the board is empty again
    Unclear, // something of a dart's size changed that isn't recognized as one
    Disturbed, // something large changed for good, like the light or a camera's position
    TooDark, // nothing can be seen; reported once
    BrightAgain, // the end of that
    Restless, // something moves all the time, so nothing can be evaluated; reported once
    CalmAgain, // the end of that
    Ready // the board was seen for the first time
};

struct BoardEvent
{
    BoardEventType type;
    std::chrono::microseconds timestamp { 0 }; // when it had come to rest
    FoundDart dart; // for Dart and DartRemoved
    int dartCount = 0; // in the board since the last takeout, as far as known
    std::string problem; // for Unclear, Disturbed, TooDark and Restless
    std::vector<DartView> views; // what it was concluded from, if anything
};

// What the app is told about a dart.
common::DeviceMessage toHitMessage(const FoundDart &dart);

// Follows what happens on the board: waits until something moves and is at
// rest again, then compares the pictures with those from before. Something
// that only passes by, like a dart bouncing off, leaves no trace. Neither
// does a change of the light that affects the whole board alike.
//
// Not thread-safe; feed it the frames of all cameras in the order they were
// taken. Works as soon as two cameras have a model.
class BoardWatcher
{
public:
    using EventHandler = std::function<void(const BoardEvent &)>;

    explicit BoardWatcher(std::size_t cameraCount);

    void setEventHandler(EventHandler handler);

    // Without a model the camera is ignored. The board as it is when the
    // first two cameras have one counts as empty; if it isn't, that is
    // corrected as soon as those darts are pulled out.
    void setModel(std::size_t camera, const std::optional<CameraModel> &model);

    void addFrame(std::size_t camera, const Frame &frame);

private:
    struct Camera
    {
        std::optional<CameraModel> model;
        cv::Mat1b surface; // the board itself; behind it, the light may change
        cv::Mat1b dartSpace;
        cv::Mat1b smallDartSpace;
        cv::Mat1b beds; // findBedMap()
        std::deque<cv::Mat1b> smallPictures; // the last few, to notice movement
        std::deque<Frame> restingFrames; // the last few since the last movement
        std::chrono::microseconds lastMovement { 0 };
        int movedPixels = 0; // then
    };

    // The board as once understood, by camera. Empty pictures: not known.
    struct Reference
    {
        std::vector<cv::Mat> before;
        std::vector<cv::Mat> empty; // without darts
        bool occupied = false; // not empty since the last takeout
        int dartCount = 0;
        // Where each dart of this turn changed the picture, by camera (empty:
        // not seen there). Recognized or not.
        std::vector<std::vector<cv::Mat1b>> darts;
    };

    enum class Finding
    {
        Unknown,
        Unchanged,
        Understood
    };

    void reset();
    bool isAtRest() const;
    std::chrono::microseconds getLastMovement() const;
    void evaluate(std::chrono::microseconds now);
    bool isTooDark(const std::vector<cv::Mat> &pictures, std::chrono::microseconds now);
    void endDarkness();
    void watchRestlessness(std::chrono::microseconds now);
    Finding recognize(Reference &reference, const std::vector<cv::Mat> &pictures, std::string &problem);
    void giveUp(const std::vector<cv::Mat> &pictures, const std::string &problem);
    void settle(std::chrono::microseconds now);

    // Compares with the cameras' pictures from before; leaves out cameras
    // that have none.
    std::vector<DartView> compare(const std::vector<cv::Mat> &before, const std::vector<cv::Mat> &after) const;
    // As at 1280x720, see toReferenceArea().
    int countChangedOnBoard(const DartView &view) const;
    bool isEmpty(const Reference &reference, const std::vector<cv::Mat> &pictures) const;
    // After darts were removed: the only way a turn ends.
    bool isNowEmpty(const Reference &reference, const std::vector<cv::Mat> &pictures) const;
    // Every dart of this turn is gone, whatever else changed on the board --
    // and, with elsewhereToo, nothing new appeared where none of them was
    // (the next dart).
    bool areDartsGone(const Reference &reference, const std::vector<cv::Mat> &pictures,
                      bool elsewhereToo = true) const;
    void rememberDart(Reference &reference, const std::vector<DartView> &views) const;
    // Changed in two cameras where no dart of this turn was.
    bool isSomethingNew(const Reference &reference, const std::vector<DartView> &views) const;
    void accept(Reference &reference, const std::vector<cv::Mat> &pictures) const;
    void takeOut(Reference &reference, const std::vector<cv::Mat> &pictures);
    void emitEvent(BoardEvent event);

    EventHandler mEventHandler;
    std::vector<Camera> mCameras;
    Reference mCurrent;
    // From before something that wasn't understood. If that goes away
    // again, like somebody standing in front of the board, this continues.
    std::optional<Reference> mTrusted;
    // Darts are being pulled, but the board isn't empty yet. Whatever else
    // changes meanwhile and looks like darts gone is part of that. Only the
    // empty board ends the turn (a takeout); this ends with it or the next
    // dart.
    bool mPulling;
    // The last movement after which the board was checked for darts left
    // while pulling paused: checked once per pause, not with every frame.
    std::optional<std::chrono::microseconds> mPauseChecked;
    bool mMoved; // something may have changed since the last evaluation
    std::chrono::microseconds mNextEvaluation;
    std::chrono::microseconds mNextRoutineCheck; // even if nothing moves: the light changes slowly
    std::optional<std::chrono::microseconds> mUnclearSince;
    // Such a change, if it is no larger than a dart, and why it wasn't
    // recognized: given up on as soon as something moves again, before the
    // next dart joins it.
    std::optional<std::vector<cv::Mat>> mUnclearPictures;
    std::string mUnclearProblem;
    std::optional<std::chrono::microseconds> mDarkSince;
    bool mDarknessReported;
    std::optional<std::chrono::microseconds> mLastRest;
    bool mRestlessnessReported;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_BOARDWATCHER_H

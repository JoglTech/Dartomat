#include "detection/BoardWatcher.h"

#include <algorithm>
#include <utility>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>

namespace dartomat::detection {

namespace {

using std::chrono::microseconds;
using std::chrono::milliseconds;

// Movement is watched at a quarter of the size, which is quick to decode.
constexpr int kReduction = 4;
constexpr std::size_t kComparedPictures = 4; // compare with the one before the previous two
constexpr int kMovedBrightness = 12;
constexpr int kMovedPixels = 25;

constexpr auto kRestTime = milliseconds(250);
constexpr std::size_t kAveragedFrames = 5;

constexpr int kUnchangedPixels = 150; // new holes, a wire that was touched
constexpr auto kUnclearRetry = milliseconds(500);
// Longer than anyone holds still in front of the board.
constexpr auto kUnclearTimeout = milliseconds(3000);

cv::Mat average(const std::deque<Frame> &frames)
{
    cv::Mat sum;
    int count = 0;
    for (const Frame &frame : frames) {
        const cv::Mat picture = decodeFrame(frame);
        if (picture.empty()) {
            continue;
        }
        if (sum.empty()) {
            sum = cv::Mat::zeros(picture.size(), CV_32FC3);
        }
        cv::add(sum, picture, sum, cv::noArray(), CV_32F);
        ++count;
    }
    cv::Mat result;
    if (count > 0) {
        sum.convertTo(result, CV_8U, 1.0 / count);
    }
    return result;
}

} // namespace

common::DeviceMessage toHitMessage(const FoundDart &dart)
{
    const common::BoardField field = common::fieldAt(dart.position);
    const bool bull = field.ring == common::Ring::InnerBull || field.ring == common::Ring::OuterBull;
    return common::DeviceMessage::hit(bull ? 25 : field.sector, field.ring);
}

BoardWatcher::BoardWatcher(std::size_t cameraCount)
    : mCameras(cameraCount)
    , mMoved(true)
    , mOccupied(false)
    , mNextEvaluation(0)
{
}

void BoardWatcher::setEventHandler(EventHandler handler)
{
    mEventHandler = std::move(handler);
}

void BoardWatcher::setModel(std::size_t camera, const std::optional<CameraModel> &model)
{
    Camera &changed = mCameras.at(camera);
    changed.model = model;
    if (model) {
        changed.surface = findBoardRegion(*model, 0);
        changed.dartSpace = findBoardRegion(*model, kDartSpace);
        changed.smallDartSpace = findBoardRegion(*model, kDartSpace, kReduction);
    }
    forgetPictures();
}

void BoardWatcher::forgetPictures()
{
    for (Camera &camera : mCameras) {
        camera.smallPictures.clear();
        camera.restingFrames.clear();
        camera.before = cv::Mat();
        camera.empty = cv::Mat();
    }
    mMoved = true;
    mOccupied = false;
    mNextEvaluation = microseconds(0);
    mUnclearSince.reset();
}

void BoardWatcher::addFrame(std::size_t index, const Frame &frame)
{
    Camera &camera = mCameras.at(index);
    if (!camera.model || frame.jpeg.empty()) {
        return;
    }
    const cv::Mat1b picture = cv::imdecode(frame.jpeg, cv::IMREAD_REDUCED_GRAYSCALE_4);
    if (picture.size() != camera.smallDartSpace.size()) {
        return; // damaged, happens every few seconds
    }

    if (camera.smallPictures.empty()) {
        camera.lastMovement = frame.timestamp;
    } else {
        cv::Mat1b difference;
        cv::absdiff(picture, camera.smallPictures.front(), difference);
        const int moved = cv::countNonZero((difference > kMovedBrightness) & camera.smallDartSpace);
        if (moved > kMovedPixels) {
            camera.lastMovement = frame.timestamp;
            camera.restingFrames.clear();
            mMoved = true;
            mNextEvaluation = microseconds(0);
            mUnclearSince.reset();
        }
    }
    camera.smallPictures.push_back(picture);
    if (camera.smallPictures.size() >= kComparedPictures) {
        camera.smallPictures.pop_front();
    }
    camera.restingFrames.push_back(frame);
    if (camera.restingFrames.size() > kAveragedFrames) {
        camera.restingFrames.pop_front();
    }

    if (mMoved && frame.timestamp >= mNextEvaluation && isAtRest()) {
        evaluate(frame.timestamp);
    }
}

bool BoardWatcher::isAtRest() const
{
    int active = 0;
    for (const Camera &camera : mCameras) {
        if (!camera.model) {
            continue;
        }
        ++active;
        if (camera.restingFrames.size() < kAveragedFrames
            || camera.restingFrames.back().timestamp - camera.lastMovement < kRestTime) {
            return false;
        }
    }
    return active >= 2;
}

void BoardWatcher::evaluate(microseconds now)
{
    std::vector<Camera *> active;
    std::vector<DartView> views;
    for (std::size_t i = 0; i < mCameras.size(); ++i) {
        Camera &camera = mCameras[i];
        if (!camera.model) {
            continue;
        }
        active.push_back(&camera);
        views.push_back({ *camera.model, camera.before, average(camera.restingFrames), {}, i });
        if (views.back().after.empty()) {
            return;
        }
    }
    const auto understood = [&] {
        for (std::size_t i = 0; i < active.size(); ++i) {
            active[i]->before = views[i].after;
        }
        mMoved = false;
        mUnclearSince.reset();
    };
    const auto isUnchanged = [](const PictureChange &change) { return change.pixels < kUnchangedPixels; };

    if (std::any_of(active.begin(), active.end(), [](const Camera *camera) { return camera->before.empty(); })) {
        understood();
        for (Camera *camera : active) {
            camera->empty = camera->before;
        }
        return;
    }

    bool unchanged = true;
    bool surfaceUnchanged = true;
    bool empty = true;
    for (std::size_t i = 0; i < active.size(); ++i) {
        const cv::Mat &before = views[i].before;
        const cv::Mat &after = views[i].after;
        views[i].change = comparePictures(before, after, active[i]->dartSpace);
        unchanged = unchanged && isUnchanged(views[i].change);
        surfaceUnchanged = surfaceUnchanged && isUnchanged(comparePictures(before, after, active[i]->surface));
        empty = empty && isUnchanged(comparePictures(active[i]->empty, after, active[i]->surface));
    }
    if (unchanged) {
        understood(); // keeps up with slow changes of the light
        return;
    }
    if (empty && mOccupied) {
        understood();
        for (Camera *camera : active) {
            camera->empty = camera->before;
        }
        mOccupied = false;
        emitEvent({ BoardEventType::Takeout, {}, {}, {}, {} });
        return;
    }
    std::string problem;
    if (const auto dart = findDart(views, &problem)) {
        understood();
        mOccupied = true;
        emitEvent({ dart->removed ? BoardEventType::DartRemoved : BoardEventType::Dart, {}, *dart, {}, views });
        return;
    }
    if (surfaceUnchanged) {
        understood(); // something in the room behind the board
        return;
    }

    // Probably a hand or somebody in the way. Wait for them to leave, but
    // not forever: it may as well be a lamp that was switched on.
    if (!mUnclearSince) {
        mUnclearSince = now;
    }
    mNextEvaluation = now + kUnclearRetry;
    if (now - *mUnclearSince >= kUnclearTimeout) {
        understood();
        mOccupied = true;
        emitEvent({ BoardEventType::Unclear, {}, {}, problem, views });
    }
}

void BoardWatcher::emitEvent(BoardEvent event)
{
    if (!mEventHandler) {
        return;
    }
    for (const Camera &camera : mCameras) {
        if (camera.model) {
            event.timestamp = std::max(event.timestamp, camera.lastMovement);
        }
    }
    mEventHandler(event);
}

} // namespace dartomat::detection

#include "detection/BoardWatcher.h"

#include <algorithm>
#include <thread>
#include <utility>

#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

using std::chrono::microseconds;
using std::chrono::milliseconds;

// All numbers of pixels here are those of a 1280x720 picture; other cameras
// are measured as if they had that size (see getPixelScale()).

// Movement is watched at a quarter of the size, which is quick to decode.
constexpr int kReduction = 4;
constexpr std::size_t kComparedPictures = 4; // compare with the one before the previous two
constexpr int kMovedBrightness = 12;
constexpr int kMovedPixels = 25;

// Lamps flicker: up to this ratio a different brightness is no movement.
constexpr double kMaxFlicker = 1.3;
constexpr auto kRestlessTime = milliseconds(15000);

constexpr auto kRestTime = milliseconds(250);
constexpr std::size_t kAveragedFrames = 5;

constexpr int kUnchangedPixels = 150; // new holes, a wire that was touched
// A dart close to the edge of the board shows only its tip on the board from
// some cameras (measured: 45-80 pixels), its body in front of the surround.
// A change that touches the board like that isn't something in the room.
constexpr int kTouchedPixels = 30;
constexpr int kDartLikePixels = 400; // on and around the board
constexpr auto kUnclearRetry = milliseconds(500);
// Longer than anyone holds still in front of the board.
constexpr auto kUnclearTimeout = milliseconds(3000);
constexpr auto kRoutineInterval = milliseconds(5000);
// Whoever pulls darts one by one doesn't pause that long. Ends the turn when
// all counted darts are out but the board doesn't look quite empty (2 s at
// the user's request, 2026-12-24; was 4 s).
constexpr auto kPullingTime = milliseconds(2000);

constexpr double kRemovalShare = 0.8; // see findRemovedShare()

// A dart is gone where its picture looks like the empty board again: up to
// this share of where it changed the picture may still differ (the hole it
// left, a wire it moved, the light). One that is still there differs in
// nearly all of it.
constexpr double kDartLeft = 0.3;
// Smaller views of a dart say little about it.
constexpr int kMinDartView = 300;
constexpr std::size_t kMaxRememberedDarts = 12;
// Elsewhere, more than this in two cameras is something new, like the next
// dart (an edge dart: about 800 pixels).
constexpr int kNewPixels = 500;

// The first picture in the light of the second one, as far as it may be
// flickering. A camera reads the picture row by row, so the light can differ
// between them: it is measured per band. A dart or a hand's edge covers only
// a part of a band and stays visible.
// The scale is getPixelScale() of the camera.
cv::Mat1b withoutFlicker(const cv::Mat1b &picture, const cv::Mat1b &target, const cv::Mat1b &region, double scale)
{
    const int bandHeight = std::max(1, cvRound(10 * scale));
    const auto minPixels = static_cast<std::size_t>(std::max(1, cvRound(30 * scale * scale)));
    constexpr int kMinBrightness = 20;
    constexpr int kWashedOut = 250;
    cv::Mat1b result = picture.clone();
    std::vector<float> ratios;
    for (int top = 0; top < picture.rows; top += bandHeight) {
        const int bottom = std::min(top + bandHeight, picture.rows);
        ratios.clear();
        for (int y = top; y < bottom; ++y) {
            for (int x = 0; x < picture.cols; ++x) {
                const int before = picture(y, x);
                const int after = target(y, x);
                if (region(y, x) != 0 && before >= kMinBrightness && before < kWashedOut && after < kWashedOut) {
                    ratios.push_back(static_cast<float>(after) / static_cast<float>(before));
                }
            }
        }
        if (ratios.size() < minPixels) {
            continue;
        }
        const auto middle = ratios.begin() + static_cast<std::ptrdiff_t>(ratios.size() / 2);
        std::nth_element(ratios.begin(), middle, ratios.end());
        if (*middle < kMaxFlicker && *middle > 1 / kMaxFlicker) {
            cv::Mat band = result.rowRange(top, bottom);
            band.convertTo(band, -1, *middle);
        }
    }
    return result;
}

bool isUnchanged(int pixels)
{
    return pixels < kUnchangedPixels;
}

std::size_t countKnown(const std::vector<cv::Mat> &pictures)
{
    return static_cast<std::size_t>(
        std::count_if(pictures.begin(), pictures.end(), [](const cv::Mat &picture) { return !picture.empty(); }));
}

// Runs work(0) ... work(count - 1) at the same time: the cameras' pictures
// are independent of each other until they are combined.
template <typename Work>
void inParallel(std::size_t count, const Work &work)
{
    std::vector<std::thread> threads;
    for (std::size_t i = 1; i < count; ++i) {
        threads.emplace_back([&work, i] { work(i); });
    }
    if (count > 0) {
        work(0);
    }
    for (std::thread &thread : threads) {
        thread.join();
    }
}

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
    , mPulling(false)
    , mDarknessReported(false)
    , mRestlessnessReported(false)
{
    reset();
}

void BoardWatcher::setEventHandler(EventHandler handler)
{
    mEventHandler = std::move(handler);
}

void BoardWatcher::setModel(std::size_t index, const std::optional<CameraModel> &model)
{
    Camera &camera = mCameras.at(index);
    camera = Camera();
    camera.model = model;
    if (model) {
        camera.surface = findBoardRegion(*model, 0);
        camera.dartSpace = findBoardRegion(*model, kDartSpace);
        camera.smallDartSpace = findBoardRegion(*model, kDartSpace, kReduction);
        camera.beds = findBedMap(*model);
    }
    if (std::none_of(mCameras.begin(), mCameras.end(), [](const Camera &other) { return other.model.has_value(); })) {
        endDarkness();
        if (std::exchange(mRestlessnessReported, false)) {
            emitEvent({ BoardEventType::CalmAgain, {}, {}, 0, {}, {} });
        }
        reset();
        return;
    }

    // The other cameras still know the board and its darts.
    for (Reference *reference : { &mCurrent, mTrusted ? &*mTrusted : nullptr }) {
        if (reference) {
            reference->before[index] = cv::Mat();
            reference->empty[index] = cv::Mat();
            for (std::vector<cv::Mat1b> &dart : reference->darts) {
                dart[index] = cv::Mat1b(); // it may see the board from elsewhere now
            }
        }
    }
    mMoved = true;
    mNextEvaluation = microseconds(0);
    mUnclearSince.reset();
    mUnclearPictures.reset(); // without this camera's view of it
}

void BoardWatcher::reset()
{
    mCurrent = Reference();
    mCurrent.before.resize(mCameras.size());
    mCurrent.empty.resize(mCameras.size());
    mTrusted.reset();
    mPulling = false;
    mPauseChecked.reset();
    mMoved = true;
    mNextEvaluation = microseconds(0);
    mNextRoutineCheck = microseconds(0);
    mUnclearSince.reset();
    mUnclearPictures.reset();
    mDarkSince.reset();
    mDarknessReported = false;
    mLastRest.reset();
    mRestlessnessReported = false;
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
        const cv::Size size = camera.model->pictureSize;
        cv::absdiff(picture,
                    withoutFlicker(camera.smallPictures.front(), picture, camera.smallDartSpace, getPixelScale(size)),
                    difference);
        const int moved = cv::countNonZero((difference > kMovedBrightness) & camera.smallDartSpace);
        if (toReferenceArea(moved, size) > kMovedPixels) {
            camera.movedPixels = moved;
            camera.lastMovement = frame.timestamp;
            camera.restingFrames.clear();
            // A dart that wasn't recognized: reported now, or the next one
            // would be compared together with it.
            if (mUnclearPictures) {
                const std::vector<cv::Mat> pictures = std::move(*mUnclearPictures);
                mUnclearPictures.reset();
                giveUp(pictures, mUnclearProblem);
            }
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

    watchRestlessness(frame.timestamp);
    if ((mMoved || frame.timestamp >= mNextRoutineCheck) && frame.timestamp >= mNextEvaluation && isAtRest()) {
        evaluate(frame.timestamp);
    }
    // Pulling goes on however slowly, until the board is empty or the next
    // dart arrives. But once all darts are out and nothing moves for a while,
    // the board is taken as empty even if it doesn't look quite like before:
    // a wire or the number ring moved while pulling, a bit of a flight stayed
    // on it, the light changed during the leg, or the empty board isn't known
    // (all cameras calibrated anew). What it looks like now is the new empty
    // board. "All out": as far as counted, or -- the count is off when darts
    // were pulled together -- every dart of this turn looks gone, whatever
    // else changed (that something staying changed made it wait forever).
    if (mPulling && mCurrent.occupied && !mMoved && frame.timestamp - getLastMovement() >= kPullingTime) {
        const microseconds lastMovement = getLastMovement();
        if (mCurrent.dartCount == 0 || countKnown(mCurrent.empty) < 2) {
            takeOut(mCurrent, mCurrent.before);
        } else if (mPauseChecked != lastMovement) {
            mPauseChecked = lastMovement;
            if (areDartsGone(mCurrent, mCurrent.before, false)) {
                takeOut(mCurrent, mCurrent.before);
            }
        }
    }
}

void BoardWatcher::watchRestlessness(microseconds now)
{
    if (isAtRest()) {
        mLastRest = now;
        if (std::exchange(mRestlessnessReported, false)) {
            emitEvent({ BoardEventType::CalmAgain, {}, {}, 0, {}, {} });
        }
        return;
    }
    if (!mLastRest) {
        mLastRest = now;
    }
    if (mRestlessnessReported || now - *mLastRest < kRestlessTime) {
        return;
    }
    // With fewer than two cameras there is another problem.
    std::string cameras;
    int active = 0;
    for (std::size_t i = 0; i < mCameras.size(); ++i) {
        active += mCameras[i].model ? 1 : 0;
        if (mCameras[i].model && now - mCameras[i].lastMovement < kRestTime) {
            cameras += " " + std::to_string(i + 1) + " (" + std::to_string(mCameras[i].movedPixels) + " pixels)";
        }
    }
    if (active >= 2) {
        mRestlessnessReported = true;
        emitEvent({ BoardEventType::Restless, {}, {}, 0, "in camera" + cameras, {} });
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

microseconds BoardWatcher::getLastMovement() const
{
    microseconds last { 0 };
    for (const Camera &camera : mCameras) {
        if (camera.model) {
            last = std::max(last, camera.lastMovement);
        }
    }
    return last;
}

void BoardWatcher::evaluate(microseconds now)
{
    std::vector<cv::Mat> pictures(mCameras.size());
    inParallel(mCameras.size(), [&](std::size_t i) {
        if (mCameras[i].model) {
            pictures[i] = average(mCameras[i].restingFrames);
        }
    });
    for (std::size_t i = 0; i < mCameras.size(); ++i) {
        if (mCameras[i].model && pictures[i].empty()) {
            return;
        }
    }
    if (isTooDark(pictures, now)) {
        mNextEvaluation = now + kUnclearRetry;
        return;
    }
    if (countKnown(mCurrent.before) < 2) { // at the start, or nearly all cameras were moved
        accept(mCurrent, pictures);
        settle(now);
        emitEvent({ BoardEventType::Ready, {}, {}, mCurrent.dartCount, {}, {} });
        return;
    }

    std::string problem;
    switch (recognize(mCurrent, pictures, problem)) {
    case Finding::Understood:
        mTrusted.reset();
        settle(now);
        return;
    case Finding::Unchanged:
        settle(now);
        return;
    case Finding::Unknown:
        break;
    }
    std::string ignored;
    if (mTrusted && recognize(*mTrusted, pictures, ignored) != Finding::Unknown) {
        mCurrent = std::move(*mTrusted);
        mTrusted.reset();
        settle(now);
        return;
    }
    const std::vector<DartView> views = compare(mCurrent.before, pictures);
    if (std::all_of(views.begin(), views.end(), [this](const DartView &view) {
            const int onBoard = countChangedOnBoard(view);
            const bool touchesBoard
                = onBoard >= kTouchedPixels && toReferenceArea(view.change.pixels, view.model.pictureSize) >= kDartLikePixels;
            return isUnchanged(onBoard) && !touchesBoard;
        })) {
        // Something in the room behind the board. The board itself didn't
        // change, so it stays as known empty.
        mCurrent.before = pictures;
        settle(now);
        return;
    }

    // Probably a hand or somebody in the way. Wait for them to leave, but
    // not forever: it may as well be a lamp that was switched on.
    if (!mUnclearSince) {
        mUnclearSince = now;
    }
    // Or a dart that isn't recognized: then the next movement is the next
    // dart (nobody throws while pulling darts).
    const bool dartSized = isDartSized(views);
    if (dartSized && !mPulling) {
        mUnclearPictures = pictures;
        mUnclearProblem = problem;
    } else {
        mUnclearPictures.reset();
    }
    mNextEvaluation = now + kUnclearRetry;
    if (now - *mUnclearSince >= kUnclearTimeout) {
        giveUp(pictures, problem);
        settle(now);
    }
}

bool BoardWatcher::isTooDark(const std::vector<cv::Mat> &pictures, microseconds now)
{
    for (std::size_t i = 0; i < pictures.size(); ++i) {
        if (pictures[i].empty() || findWhiteLevel(pictures[i], mCameras[i].surface) >= kMinWhiteLevel) {
            continue;
        }
        if (!mDarkSince) {
            mDarkSince = now;
        }
        if (now - *mDarkSince >= kUnclearTimeout && !mDarknessReported) {
            mDarknessReported = true;
            emitEvent({ BoardEventType::TooDark, {}, {}, 0, "in camera " + std::to_string(i + 1), {} });
        }
        return true;
    }
    endDarkness();
    return false;
}

void BoardWatcher::endDarkness()
{
    mDarkSince.reset();
    if (std::exchange(mDarknessReported, false)) {
        emitEvent({ BoardEventType::BrightAgain, {}, {}, 0, {}, {} });
    }
}

BoardWatcher::Finding BoardWatcher::recognize(Reference &reference, const std::vector<cv::Mat> &pictures,
                                              std::string &problem)
{
    std::vector<DartView> views = compare(reference.before, pictures);
    if (views.size() < 2) {
        return Finding::Unknown;
    }
    if (std::all_of(views.begin(), views.end(),
                    [](const DartView &view) {
                        return isUnchanged(toReferenceArea(view.change.pixels, view.model.pictureSize));
                    })) {
        accept(reference, pictures); // keeps up with slow changes of the light
        return Finding::Unchanged;
    }
    if (reference.occupied && (isEmpty(reference, pictures) || areDartsGone(reference, pictures))) {
        takeOut(reference, pictures);
        return Finding::Understood;
    }
    if (reference.dartCount > 0 && !mPulling) {
        for (DartView &view : views) {
            const cv::Mat &empty = reference.empty[view.camera];
            const cv::Mat &before = reference.before[view.camera];
            if (!empty.empty() && !before.empty()) {
                const Camera &camera = mCameras[view.camera];
                view.otherDarts =
                    comparePictures(matchBrightness(empty, before, camera.surface), before, camera.dartSpace).mask;
            }
        }
    }
    const auto dart = findDart(views, &problem);
    if (!dart) {
        return Finding::Unknown;
    }

    if (!dart->removed) {
        mPulling = false;
        reference.occupied = true;
        ++reference.dartCount;
        rememberDart(reference, views);
        accept(reference, pictures);
        emitEvent({ BoardEventType::Dart, {}, *dart, reference.dartCount, {}, std::move(views) });
        return Finding::Understood;
    }

    reference.dartCount = std::max(0, reference.dartCount - 1);
    if (reference.occupied && isNowEmpty(reference, pictures)) {
        takeOut(reference, pictures);
        return Finding::Understood;
    }
    accept(reference, pictures);
    mPulling = reference.occupied;
    emitEvent({ BoardEventType::DartRemoved, {}, *dart, reference.dartCount, {}, std::move(views) });
    return Finding::Understood;
}

void BoardWatcher::giveUp(const std::vector<cv::Mat> &pictures, const std::string &problem)
{
    std::vector<DartView> views = compare(mCurrent.before, pictures);
    int mostPixels = 0;
    for (const DartView &view : views) {
        mostPixels = std::max(mostPixels, countChangedOnBoard(view));
    }
    // While darts are being pulled, whatever else changes on the board is
    // part of that (a hand, darts pulled together, a bent flight) -- nobody
    // throws in the meantime.
    // But not something that appeared: that is a dart, if not recognized.
    // Something where no dart of this turn was is the next dart, not part of
    // pulling (if the board wasn't recognized as empty before).
    const double removedShare = findRemovedShare(views);
    const bool pulling = mPulling && removedShare > 0.5 && !isSomethingNew(mCurrent, views);
    if ((mostPixels < 3 * kMaxDartPixels && removedShare > kRemovalShare)
        || (pulling && mostPixels < 6 * kMaxDartPixels)) {
        mTrusted.reset();
        mCurrent.dartCount = std::max(0, mCurrent.dartCount - 2);
        if (mCurrent.occupied && isNowEmpty(mCurrent, pictures)) {
            takeOut(mCurrent, pictures); // the last ones at once
            return;
        }
        accept(mCurrent, pictures);
        mPulling = mCurrent.occupied;
        emitEvent({ BoardEventType::DartsRemoved, {}, {}, mCurrent.dartCount, {}, std::move(views) });
        return;
    }

    if (!mTrusted) {
        mTrusted = mCurrent;
    }
    if (!isDartSized(views)) {
        for (const DartView &view : views) {
            if (countChangedOnBoard(view) > kMaxDartPixels) {
                mCurrent.empty[view.camera] = cv::Mat(); // no longer looks like that
            }
        }
        accept(mCurrent, pictures);
        emitEvent({ BoardEventType::Disturbed, {}, {}, mCurrent.dartCount, problem, std::move(views) });
        return;
    }
    mCurrent.occupied = true;
    ++mCurrent.dartCount;
    rememberDart(mCurrent, views);
    accept(mCurrent, pictures);
    emitEvent({ BoardEventType::Unclear, {}, {}, mCurrent.dartCount, problem, std::move(views) });
}

void BoardWatcher::settle(microseconds now)
{
    mMoved = false;
    mUnclearSince.reset();
    mUnclearPictures.reset();
    mNextRoutineCheck = now + kRoutineInterval;
}

std::vector<DartView> BoardWatcher::compare(const std::vector<cv::Mat> &before, const std::vector<cv::Mat> &after) const
{
    std::vector<std::optional<DartView>> found(mCameras.size());
    inParallel(mCameras.size(), [&](std::size_t i) {
        const Camera &camera = mCameras[i];
        if (before[i].empty() || after[i].empty()) {
            return;
        }
        DartView view { *camera.model, matchBrightness(before[i], after[i], camera.surface), after[i], {}, i, {},
                        camera.beds };
        view.change = comparePictures(view.before, view.after, camera.dartSpace);
        found[i] = std::move(view);
    });
    std::vector<DartView> views;
    for (std::optional<DartView> &view : found) {
        if (view) {
            views.push_back(std::move(*view));
        }
    }
    return views;
}

int BoardWatcher::countChangedOnBoard(const DartView &view) const
{
    return toReferenceArea(cv::countNonZero(view.change.mask & mCameras[view.camera].surface),
                           view.model.pictureSize);
}

bool BoardWatcher::isNowEmpty(const Reference &reference, const std::vector<cv::Mat> &pictures) const
{
    if (areDartsGone(reference, pictures)) {
        return true;
    }
    const std::vector<DartView> views = compare(reference.empty, pictures);
    if (views.size() < 2) {
        return reference.dartCount == 0; // not known how it looks: as far as counted
    }
    // Or the board wasn't empty then (darts left in it at the start): what
    // differs is mostly gone rather than added.
    return std::all_of(views.begin(), views.end(),
                       [this](const DartView &view) { return isUnchanged(countChangedOnBoard(view)); })
        || findRemovedShare(views) > kRemovalShare;
}

bool BoardWatcher::areDartsGone(const Reference &reference, const std::vector<cv::Mat> &pictures,
                                bool elsewhereToo) const
{
    if (reference.darts.empty() || countKnown(reference.empty) < 2) {
        return false;
    }
    const std::vector<DartView> views = compare(reference.empty, pictures);
    for (const std::vector<cv::Mat1b> &dart : reference.darts) {
        int judged = 0;
        for (const DartView &view : views) {
            const cv::Mat1b &where = dart[view.camera];
            const int size = where.empty() ? 0 : cv::countNonZero(where);
            if (toReferenceArea(size, view.model.pictureSize) < kMinDartView) {
                continue;
            }
            ++judged;
            if (cv::countNonZero(view.change.mask & where) > kDartLeft * size) {
                return false; // still there, or something else in its place
            }
        }
        if (judged == 0) {
            return false; // can't tell
        }
    }
    return !elsewhereToo || !isSomethingNew(reference, views); // like the next dart
}

bool BoardWatcher::isSomethingNew(const Reference &reference, const std::vector<DartView> &views) const
{
    int newViews = 0;
    for (const DartView &view : views) {
        cv::Mat1b elsewhere = view.change.mask.clone();
        for (const std::vector<cv::Mat1b> &dart : reference.darts) {
            if (!dart[view.camera].empty()) {
                cv::Mat1b around;
                cv::dilate(dart[view.camera], around, cv::Mat(), cv::Point(-1, -1),
                           std::max(1, cvRound(5 * getPixelScale(view.model.pictureSize))));
                elsewhere.setTo(0, around);
            }
        }
        newViews += toReferenceArea(cv::countNonZero(elsewhere), view.model.pictureSize) > kNewPixels ? 1 : 0;
    }
    return newViews >= 2;
}

void BoardWatcher::rememberDart(Reference &reference, const std::vector<DartView> &views) const
{
    if (reference.darts.size() >= kMaxRememberedDarts) {
        return;
    }
    std::vector<cv::Mat1b> dart(mCameras.size());
    for (const DartView &view : views) {
        dart[view.camera] = view.change.mask.clone();
    }
    reference.darts.push_back(std::move(dart));
}

bool BoardWatcher::isEmpty(const Reference &reference, const std::vector<cv::Mat> &pictures) const
{
    const std::vector<DartView> views = compare(reference.empty, pictures);
    return views.size() >= 2 && std::all_of(views.begin(), views.end(), [this](const DartView &view) {
        return isUnchanged(countChangedOnBoard(view));
    });
}

void BoardWatcher::accept(Reference &reference, const std::vector<cv::Mat> &pictures) const
{
    reference.before = pictures;
    if (!reference.occupied) {
        reference.empty = pictures;
    }
}

void BoardWatcher::takeOut(Reference &reference, const std::vector<cv::Mat> &pictures)
{
    reference.occupied = false;
    reference.dartCount = 0;
    reference.darts.clear();
    accept(reference, pictures);
    mPulling = false;
    emitEvent({ BoardEventType::Takeout, {}, {}, 0, {}, {} });
}

void BoardWatcher::emitEvent(BoardEvent event)
{
    if (mEventHandler) {
        event.timestamp = getLastMovement();
        mEventHandler(event);
    }
}

} // namespace dartomat::detection

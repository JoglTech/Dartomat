// Unit tests for detection/, with pictures from a recording: two rounds of
// real darts, some of them close to a wire or next to each other.

#include <array>
#include <cmath>
#include <functional>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>

#include <opencv2/imgproc.hpp>

#include "calibration/BoardCalibrator.h"
#include "detection/BoardWatcher.h"
#include "detection/Diagnostics.h"
#include "protocol/DartomatProtocol.h"
#include "tests/TestCameras.h"
#include "tests/TestSupport.h"
#include "vision/DartDetector.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

constexpr std::size_t kCameras = 3;
using JpegSet = std::array<std::vector<unsigned char>, kCameras>;

// The test pictures are 1280x720. Other cameras give larger or smaller ones:
// the pictures are then resized by this factor.
double gPictureScale = 1;

JpegSet load(const std::string &name)
{
    JpegSet set;
    for (std::size_t i = 0; i < kCameras; ++i) {
        std::ifstream file(TEST_DATA_DIR "/darts/" + name + "-cam" + std::to_string(i + 1) + ".jpg", std::ios::binary);
        set[i].assign(std::istreambuf_iterator<char>(file), {});
        expect(!set[i].empty(), "test picture " + name + " can be read");
        if (gPictureScale != 1 && !set[i].empty()) {
            cv::Mat picture = decodeFrame({ set[i], {} });
            cv::resize(picture, picture, {}, gPictureScale, gPictureScale,
                       gPictureScale < 1 ? cv::INTER_AREA : cv::INTER_LINEAR);
            cv::imencode(".jpg", picture, set[i], { cv::IMWRITE_JPEG_QUALITY, 95 });
        }
    }
    return set;
}

const std::array<std::optional<CameraModel>, kCameras> &getModels()
{
    static std::map<double, std::array<std::optional<CameraModel>, kCameras>> models;
    if (!models.contains(gPictureScale)) {
        std::array<std::optional<CameraModel>, kCameras> result;
        const JpegSet empty = load("empty");
        for (std::size_t i = 0; i < kCameras; ++i) {
            const auto calibration = calibrateCamera(decodeFrame({ empty[i], {} })).calibration;
            expect(calibration.has_value(),
                   "test cameras can be calibrated (pictures scaled by " + std::to_string(gPictureScale) + ")");
            if (calibration) {
                result[i] = calibration->model;
            }
        }
        models[gPictureScale] = result;
    }
    return models.at(gPictureScale);
}

JpegSet change(const JpegSet &pictures, const std::function<void(cv::Mat &, std::size_t)> &edit)
{
    JpegSet result;
    for (std::size_t i = 0; i < kCameras; ++i) {
        cv::Mat picture = decodeFrame({ pictures[i], {} });
        edit(picture, i);
        cv::imencode(".jpg", picture, result[i], { cv::IMWRITE_JPEG_QUALITY, 95 });
    }
    return result;
}

JpegSet dim(const std::string &name, double brightness)
{
    return change(load(name), [brightness](cv::Mat &picture, std::size_t) { picture *= brightness; });
}

// As large as a dart, but the cameras see it in different places.
JpegSet addSpots(const std::string &name)
{
    return change(load(name), [](cv::Mat &picture, std::size_t camera) {
        const common::BoardPosition position = common::boardPositionAt(130, 45.0 + 120.0 * static_cast<double>(camera));
        cv::circle(picture, getModels()[camera]->project(position), cvRound(25 * gPictureScale), cv::Scalar(200, 60, 200), cv::FILLED);
    });
}

// The pictures of one scene with a dart taken away: where it differs from
// the scene without it, the pictures of the empty board show through.
JpegSet withoutDart(const std::string &name, const std::string &dart, const std::string &without)
{
    const JpegSet withIt = load(dart);
    const JpegSet withoutIt = load(without);
    const JpegSet empty = load("empty");
    return change(load(name), [&](cv::Mat &picture, std::size_t camera) {
        cv::Mat difference;
        cv::absdiff(decodeFrame({ withIt[camera], {} }), decodeFrame({ withoutIt[camera], {} }), difference);
        cv::cvtColor(difference, difference, cv::COLOR_BGR2GRAY);
        cv::Mat mask = difference > 30;
        cv::dilate(mask, mask, cv::Mat(), cv::Point(-1, -1), std::max(1, cvRound(3 * gPictureScale)));
        decodeFrame({ empty[camera], {} }).copyTo(picture, mask);
    });
}

// Shows a BoardWatcher one scene after the other, like a camera would.
class Scene
{
public:
    explicit Scene(std::size_t ignoredCamera = kCameras)
        : mWatcher(kCameras)
        , mTime(0)
    {
        mWatcher.setEventHandler([this](const BoardEvent &event) { mEvents.push_back(event); });
        for (std::size_t i = 0; i < kCameras; ++i) {
            if (i != ignoredCamera) {
                mWatcher.setModel(i, getModels()[i]);
            }
        }
    }

    // Returns what happened meanwhile, e.g. "HIT 20 TREBLE; ".
    std::string show(const JpegSet &pictures, int milliseconds = 500)
    {
        const common::DartomatProtocol protocol;
        mEvents.clear();
        for (int passed = 0; passed < milliseconds; passed += 33) {
            mTime += std::chrono::milliseconds(33);
            for (std::size_t i = 0; i < kCameras; ++i) {
                mWatcher.addFrame(i, { pictures[i], mTime });
            }
        }
        std::string text;
        for (const BoardEvent &event : mEvents) {
            switch (event.type) {
            case BoardEventType::Dart:
                text += protocol.encode(toHitMessage(event.dart));
                break;
            case BoardEventType::DartRemoved:
                text += "removed " + protocol.encode(toHitMessage(event.dart));
                break;
            case BoardEventType::Takeout:
                text += "TAKEOUT";
                break;
            case BoardEventType::Unclear:
                text += "unclear";
                break;
            case BoardEventType::DartsRemoved:
                text += "several removed";
                break;
            case BoardEventType::Disturbed:
                text += "disturbed";
                break;
            case BoardEventType::TooDark:
                text += "too dark";
                break;
            case BoardEventType::BrightAgain:
                text += "bright again";
                break;
            case BoardEventType::Restless:
                text += "restless";
                break;
            case BoardEventType::CalmAgain:
                text += "calm again";
                break;
            case BoardEventType::Ready:
                continue; // each scene starts with it
            }
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
                text.pop_back(); // the protocol's line end
            }
            text += "; ";
        }
        return text;
    }
    // Alternates between pictures, like a light that flickers.
    std::string showFlickering(const std::vector<JpegSet> &pictures, int milliseconds)
    {
        std::string text;
        for (int passed = 0; passed < milliseconds; passed += 33) {
            text += show(pictures[static_cast<std::size_t>(passed / 33) % pictures.size()], 33);
        }
        return text;
    }

    std::string show(const std::string &name, int milliseconds = 500) { return show(load(name), milliseconds); }

    void replaceModel(std::size_t camera) { mWatcher.setModel(camera, getModels()[camera]); }

    const std::vector<BoardEvent> &getEvents() const { return mEvents; }

private:
    BoardWatcher mWatcher;
    std::chrono::microseconds mTime;
    std::vector<BoardEvent> mEvents;
};

void expectEvents(const std::string &events, const std::string &expected, const std::string &description)
{
    expect(events == expected, description + ": expected \"" + expected + "\", got \"" + events + "\"");
}

void testTwoRounds()
{
    Scene scene;
    expectEvents(scene.show("empty"), "", "an empty board");
    expectEvents(scene.show("d17"), "HIT 17 DOUBLE; ", "first dart");
    expect(!scene.getEvents().empty() && scene.getEvents()[0].dart.cameras == 3
               // Resized pictures are less sharp than a camera's own.
               && scene.getEvents()[0].dart.disagreement < (gPictureScale == 1 ? 1 : 1.5),
           "all cameras agree" + (scene.getEvents().empty() ? std::string() : " ("
               + std::to_string(scene.getEvents()[0].dart.cameras) + " cameras, "
               + std::to_string(scene.getEvents()[0].dart.disagreement) + " mm)"));
    expectEvents(scene.show("d17-bull"), "HIT 25 OUTER_BULL; ", "second dart");
    expectEvents(scene.show("d17-bull-bullseye"), "HIT 25 INNER_BULL; ", "third dart, right beside the second");
    expectEvents(scene.show("d17-bull-bullseye", 5000), "", "nothing happens");
    expectEvents(scene.show("empty"), "TAKEOUT; ", "takeout");
    expectEvents(scene.show("d6"), "HIT 6 DOUBLE; ", "next round");
    expectEvents(scene.show("d6-s8"), "HIT 8 SINGLE; ", "one more");
    expectEvents(scene.show("d6-s8-d20"), "HIT 20 DOUBLE; ", "and the last one");
}

void testTwoCameras()
{
    Scene scene(2);
    scene.show("empty");
    expectEvents(scene.show("d17"), "HIT 17 DOUBLE; ", "two cameras are enough");
    expectEvents(scene.show("empty"), "TAKEOUT; ", "also for the takeout");
}

void testDisturbances()
{
    const JpegSet hand = load("hand");
    Scene scene;
    expectEvents(scene.show("empty") + scene.show(hand, 100) + scene.show("empty"), "",
                 "something that only passes by isn't a dart");
    expectEvents(scene.show(hand, 1500), "", "neither is a hand that holds still");
    expectEvents(scene.show("d17"), "HIT 17 DOUBLE; ", "but the dart it leaves behind is");
    expectEvents(scene.show(hand, 1000) + scene.show("empty"), "TAKEOUT; ", "takeout by hand");

    JpegSet damaged = load("empty");
    for (auto &jpeg : damaged) {
        jpeg.resize(jpeg.size() / 100);
    }
    expectEvents(scene.show(damaged, 100) + scene.show("empty") + scene.show(JpegSet {}, 100) + scene.show("empty"), "",
                 "damaged pictures are ignored");
}

void testRemovedDart()
{
    Scene scene;
    scene.show("empty");
    scene.show("d17-bull");
    scene.show("empty");
    scene.show("d17");
    scene.show("d17-bull");
    expectEvents(scene.show("d17"), "removed HIT 25 OUTER_BULL; ", "a dart that falls out isn't a new one");
    expectEvents(scene.show("empty"), "TAKEOUT; ", "the last one leaves an empty board");

    Scene started;
    started.show("d17-bull-bullseye"); // darts left in the board
    expectEvents(started.show("d17-bull"), "removed HIT 25 INNER_BULL; ", "even if it was there from the start");
}

// Only the empty board ends a turn: not a pause with darts left in it, not
// the next dart.
void testOnlyTheEmptyBoardEndsTheTurn()
{
    Scene scene;
    scene.show("empty");
    scene.show("d17");
    scene.show("d17-bull");
    expectEvents(scene.show("d17", 2000), "removed HIT 25 OUTER_BULL; ", "a dart is pulled");
    expectEvents(scene.show("d17", 6000), "", "the other one stays in: no takeout, however long");
    expectEvents(scene.show("empty"), "TAKEOUT; ", "pulling the last one is it");
    expectEvents(scene.show("empty", 6000), "", "and only once");

    Scene next;
    next.show("empty");
    next.show("d17");
    next.show("d17-bull");
    next.show("d17");
    expectEvents(next.show("d17-bull"), "HIT 25 OUTER_BULL; ", "the next dart doesn't end the turn either");

    Scene oneByOne;
    oneByOne.show("empty");
    oneByOne.show("d17");
    oneByOne.show("d17-bull");
    oneByOne.show("d17", 2000);
    expectEvents(oneByOne.show("empty") + oneByOne.show("empty", 6000), "TAKEOUT; ", "one by one: a single takeout");
}

// Something small stays different after all darts are out: a wire or the
// number ring was moved while pulling.
JpegSet withMark(const std::string &name)
{
    return change(load(name), [](cv::Mat &picture, std::size_t camera) {
        const common::BoardPosition position = common::boardPositionAt(185, 100.0 + 120.0 * static_cast<double>(camera));
        cv::circle(picture, getModels()[camera]->project(position), cvRound(9 * gPictureScale), cv::Scalar(40, 40, 40), cv::FILLED);
    });
}



// Something on the board that stays changed after pulling, a spot of about
// 800 pixels (a bit of a flight, the number ring moved, a shadow).
JpegSet withStain(const std::string &name)
{
    return change(load(name), [](cv::Mat &picture, std::size_t camera) {
        const common::BoardPosition position = common::boardPositionAt(130, 200.0);
        cv::circle(picture, getModels()[camera]->project(position), cvRound(16 * gPictureScale), cv::Scalar(60, 120, 200), cv::FILLED);
    });
}

// From the live test on 2026-12-29: darts were recognized, but no takeout came
// any more. Three darts pulled together count as two, so one seemed left, and
// the board, changed a little elsewhere, never looked empty again.
void testStainAfterPulling()
{
    Scene scene;
    scene.show("empty");
    scene.show("d6");
    scene.show("d6-s8");
    scene.show("d6-s8-d20");
    expectEvents(scene.show(withStain("empty"), 12000), "several removed; TAKEOUT; ",
                 "all darts pulled together, the board stays a little changed: a takeout after a pause");
    expectEvents(scene.show(withStain("d17")), "HIT 17 DOUBLE; ", "the next turn starts normally");
    expectEvents(scene.show(withStain("empty")), "TAKEOUT; ", "and the board as it looks now is the empty one");

    Scene oneLeft;
    oneLeft.show("empty");
    oneLeft.show("d6");
    oneLeft.show("d6-s8");
    oneLeft.show("d6-s8-d20");
    expectEvents(oneLeft.show(withStain("d6"), 12000), "several removed; ",
                 "with a dart of the turn left in, though: no takeout, however long");
    expectEvents(oneLeft.show(withStain("empty"), 3000), "removed HIT 6 DOUBLE; TAKEOUT; ",
                 "until it is pulled too (after the pause)");
}

void testAlmostEmpty()
{
    Scene scene;
    scene.show("empty");
    scene.show("d17");
    scene.show("d17-bull");
    expectEvents(scene.show("d17", 2000), "removed HIT 25 OUTER_BULL; ", "one is pulled");
    expectEvents(scene.show("d17", 6000), "", "the other one stays in: no takeout");
    const JpegSet marked = withMark("empty");
    expectEvents(scene.show(marked, 1000), "TAKEOUT; ",
                 "the last one is pulled: a takeout, though the board looks changed a little");
    expectEvents(scene.show("d17") + scene.show(withMark("d17-bull")), "HIT 17 DOUBLE; HIT 25 OUTER_BULL; ",
                 "and the board as it looks now counts as empty");
}

// All darts pulled at once, and the board doesn't look quite like before
// (holes, a moved wire): every dart of the turn is gone, so that is the
// takeout -- right away, not only after a pause.
void testAllPulledAtOnce()
{
    Scene scene;
    scene.show("empty");
    scene.show("d6");
    scene.show("d6-s8");
    scene.show("d6-s8-d20");
    expectEvents(scene.show(withMark("empty"), 1000), "TAKEOUT; ", "three darts pulled together");
    expectEvents(scene.show("d17"), "HIT 17 DOUBLE; ", "and the next turn starts normally");

    Scene oneLeft;
    oneLeft.show("empty");
    oneLeft.show("d6");
    oneLeft.show("d6-s8");
    oneLeft.show("d6-s8-d20");
    expectEvents(oneLeft.show(withMark("d6"), 8000), "several removed; ", "one dart left in: no takeout, however long");
    expectEvents(oneLeft.show(withMark("empty"), 1000), "TAKEOUT; ", "until it is pulled too");
}

// Changes that only look like darts being pulled.
void testNoFalseTakeout()
{
    // The next dart arrives and moves another one (here: out of the board).
    Scene touched;
    touched.show("empty");
    touched.show("d17");
    touched.show("d17-bull");
    const JpegSet bullseye = withoutDart("d17-bull-bullseye", "d17", "empty");
    expectEvents(touched.show(bullseye, 2000) + touched.show(bullseye, 8000), "HIT 25 INNER_BULL; ",
                 "a dart that moves another one is the new dart, and no takeout");

    Scene third;
    third.show("empty");
    third.show("d6");
    third.show("d6-s8");
    const JpegSet d20 = withoutDart("d6-s8-d20", "d6", "empty");
    expectEvents(third.show(d20, 2000) + third.show(d20, 8000), "HIT 20 DOUBLE; ", "also as the third dart");

    // A single dart of three gone: one that fell out, or somebody pulling
    // slowly. The turn goes on until the board is empty.
    Scene fallen;
    fallen.show("empty");
    fallen.show("d6");
    fallen.show("d6-s8");
    fallen.show("d6-s8-d20");
    expectEvents(fallen.show(d20, 8000), "removed HIT 6 DOUBLE; ", "one of three darts gone doesn't end the turn");
    expectEvents(fallen.show("empty"), "TAKEOUT; ", "pulling the others does");
}

void testSeveralRemoved()
{
    Scene scene;
    scene.show("empty");
    scene.show("d6");
    scene.show("d6-s8");
    scene.show("d6-s8-d20");
    expectEvents(scene.show("d6", 4000), "several removed; ", "two darts pulled at once");
    expectEvents(scene.show("empty"), "TAKEOUT; ", "followed by the last one");

    Scene started;
    started.show("d6-s8-d20"); // darts left in the board
    expectEvents(started.show("empty", 10000), "several removed; ", "there was no turn to end");
    expectEvents(started.show("d17") + started.show("empty"), "HIT 17 DOUBLE; TAKEOUT; ", "the board is now known");

    Scene playing;
    playing.show("d6-s8");
    expectEvents(playing.show("d6-s8-d20"), "HIT 20 DOUBLE; ", "a dart next to forgotten ones");
    expectEvents(playing.show("empty", 10000), "TAKEOUT; ", "all of them pulled");
    expectEvents(playing.show("d17") + playing.show("empty"), "HIT 17 DOUBLE; TAKEOUT; ", "and all is well again");
}

void testLight()
{
    Scene scene;
    scene.show("empty");
    expectEvents(scene.show(dim("empty", 0.6), 4000), "", "less light is no event");
    expectEvents(scene.show(dim("d17", 0.6)), "HIT 17 DOUBLE; ", "darts are still detected");
    expectEvents(scene.show(dim("d17", 0.35), 4000), "", "even less light with a dart in the board");
    expectEvents(scene.show(dim("d17-bull", 0.35)), "HIT 25 OUTER_BULL; ", "one more dart");
    expectEvents(scene.show(dim("empty", 0.6)), "TAKEOUT; ", "the takeout is noticed in any light");

    expectEvents(scene.show(dim("empty", 0.05), 2000), "", "a short darkness doesn't matter");
    expectEvents(scene.show(dim("empty", 0.05), 9000), "too dark; ", "a longer one is reported once");
    expectEvents(scene.show("empty") + scene.show("d17"), "bright again; HIT 17 DOUBLE; ",
                 "it goes on when the light is back");
}

void testFlickeringLight()
{
    const auto flicker = [](const std::string &name) {
        return std::vector<JpegSet> { dim(name, 0.8), dim(name, 0.76), dim(name, 0.72), dim(name, 0.7),
                                      dim(name, 0.75) };
    };
    Scene scene;
    expectEvents(scene.showFlickering(flicker("empty"), 1500), "", "a flickering lamp isn't a movement");
    expectEvents(scene.showFlickering(flicker("d17"), 1500), "HIT 17 DOUBLE; ", "darts are detected in its light");
    expectEvents(scene.showFlickering(flicker("empty"), 1500), "TAKEOUT; ", "and so is the takeout");

    const std::vector<JpegSet> moving { load("empty"), load("hand"), load("hand"), load("empty"), load("empty") };
    expectEvents(scene.showFlickering(moving, 20000), "restless; ", "movement that doesn't end is reported once");
    expectEvents(scene.show("empty") + scene.show("d17"), "calm again; HIT 17 DOUBLE; ", "and so is its end");
}

void testUnrecognizedDart()
{
    Scene scene;
    scene.show("empty");
    scene.show("d17");
    expectEvents(scene.show(addSpots("d17"), 6000), "unclear; ", "something of a dart's size is reported once");
    expect(!scene.getEvents().empty() && scene.getEvents()[0].dartCount == 2, "and counts as a dart");
    expectEvents(scene.show(addSpots("d17-bull")), "HIT 25 OUTER_BULL; ", "the next dart is detected");
    expectEvents(scene.show("empty"), "TAKEOUT; ", "and the takeout");
    scene.show(addSpots("empty"), 6000);
    expectEvents(scene.show("empty", 6000) + scene.show("d17"), "TAKEOUT; HIT 17 DOUBLE; ",
                 "also if it was the only one");
}

// Like a dart close to the edge seen from a camera: a small part on the
// board, the rest in front of the surround. The cameras see it in different
// places, so it can't be recognized.
JpegSet addEdgeSpots(const std::string &name)
{
    return change(load(name), [](cv::Mat &picture, std::size_t camera) {
        // Measured: 65-92 pixels on the board, about 800 in all.
        const common::BoardPosition position = common::boardPositionAt(218, 30.0 + 120.0 * static_cast<double>(camera));
        cv::circle(picture, getModels()[camera]->project(position), cvRound(15 * gPictureScale), cv::Scalar(200, 60, 200), cv::FILLED);
    });
}

// From the live test on 2026-12-24: darts in D10 and D2 vanished without a
// word, and the next darts and takeouts went wrong.
void testUnrecognizedDartIsReported()
{
    // Close to the edge it isn't taken for something in the room.
    Scene edge;
    edge.show("empty");
    expectEvents(edge.show(addEdgeSpots("empty"), 6000), "unclear; ", "a dart at the edge is reported");
    expectEvents(edge.show("d17"), "HIT 17 DOUBLE; ", "the next one is detected");
    expectEvents(edge.show("empty"), "TAKEOUT; ", "and the board as known empty still is");

    // The next dart arrives before the unrecognized one is given up on.
    Scene quick;
    quick.show("empty");
    expectEvents(quick.show(addSpots("empty"), 1000), "", "not recognized yet");
    expectEvents(quick.show(addSpots("d17"), 1000), "unclear; HIT 17 DOUBLE; ",
                 "it is reported when the next one arrives, and that one is detected on its own");
    expect(!quick.getEvents().empty() && quick.getEvents().back().dartCount == 2, "both count");
    expectEvents(quick.show("empty"), "TAKEOUT; ", "and the takeout");
}

void testDisturbedView()
{
    const JpegSet hand = load("hand");
    Scene scene;
    scene.show("empty");
    expectEvents(scene.show(hand, 9000), "disturbed; ", "a hand that stays isn't taken for a dart");
    expectEvents(scene.show("empty", 6000), "", "nothing happened when it's gone again");
    scene.show(hand, 5000);
    expectEvents(scene.show("d17"), "HIT 17 DOUBLE; ", "unless it left a dart behind");
    scene.show(hand, 5000);
    expectEvents(scene.show("empty"), "TAKEOUT; ", "or took one with it");
}

void testReplacedModel()
{
    Scene scene;
    scene.show("empty");
    scene.show("d17");
    scene.replaceModel(0);
    expectEvents(scene.show("d17-bull"), "HIT 25 OUTER_BULL; ", "the other cameras carry on");
    expectEvents(scene.show("d17-bull-bullseye"), "HIT 25 INNER_BULL; ", "and the new one joins in");
    expect(!scene.getEvents().empty() && scene.getEvents()[0].dart.cameras == 3, "with all cameras");
    for (std::size_t i = 0; i < kCameras; ++i) {
        scene.replaceModel(i);
    }
    expectEvents(scene.show("d17-bull-bullseye"), "", "even if all are replaced");
    // The two darts in the bull are so close that they look like one.
    expectEvents(scene.show("empty", 10000), "removed HIT 25 INNER_BULL; TAKEOUT; ", "the takeout is noticed");
    expectEvents(scene.show("d17") + scene.show("empty"), "HIT 17 DOUBLE; TAKEOUT; ", "and the next round is normal");
}

// From the live test on 2026-12-21, 22:54: the third dart went into the
// double 16 right next to its outer wire. The coloured ring ends about a
// millimetre before the wire, so it was reported as a miss.
// A dart right next to one camera looks too large there (live test of
// 2026-12-21: 17400 and 16100 pixels); the other two cameras find it.
void testDartCloseToACamera()
{
    for (const std::string name : { "near-cam1", "near-cam2" }) {
        const JpegSet before = load(name + "-before");
        const JpegSet after = load(name);
        BoardWatcher watcher(kCameras);
        std::vector<BoardEvent> events;
        watcher.setEventHandler([&events](const BoardEvent &event) { events.push_back(event); });
        for (std::size_t i = 0; i < kCameras; ++i) {
            const auto calibration = calibrateCamera(decodeFrame({ before[i], {} })).calibration;
            expect(calibration.has_value(), "the cameras of the live test can be calibrated");
            watcher.setModel(i, calibration ? std::optional(calibration->model) : std::nullopt);
        }
        std::chrono::milliseconds time(0);
        for (const JpegSet *pictures : { &before, &after }) {
            for (int passed = 0; passed < 1000; passed += 33) {
                time += std::chrono::milliseconds(33);
                for (std::size_t i = 0; i < kCameras; ++i) {
                    watcher.addFrame(i, { (*pictures)[i], time });
                }
            }
        }
        std::string seen;
        for (const BoardEvent &event : events) {
            if (event.type != BoardEventType::Ready) {
                seen += event.type == BoardEventType::Dart ? "dart " : "other ";
            }
        }
        expect(seen == "dart ", "a dart close to one camera is recognized (" + name + "): " + seen);
    }
}

void testDartAtTheWire()
{
    const JpegSet before = load("d16-wire-before");
    const JpegSet after = load("d16-wire");
    BoardWatcher watcher(kCameras);
    std::vector<BoardEvent> events;
    watcher.setEventHandler([&events](const BoardEvent &event) { events.push_back(event); });
    for (std::size_t i = 0; i < kCameras; ++i) {
        const auto calibration = calibrateCamera(decodeFrame({ before[i], {} })).calibration;
        expect(calibration.has_value(), "the cameras of the live test can be calibrated");
        watcher.setModel(i, calibration ? std::optional(calibration->model) : std::nullopt);
    }
    std::chrono::milliseconds time(0);
    for (const JpegSet *pictures : { &before, &after }) {
        for (int passed = 0; passed < 1000; passed += 33) {
            time += std::chrono::milliseconds(33);
            for (std::size_t i = 0; i < kCameras; ++i) {
                watcher.addFrame(i, { (*pictures)[i], time });
            }
        }
    }
    const common::DartomatProtocol protocol;
    std::string hits;
    for (const BoardEvent &event : events) {
        if (event.type == BoardEventType::Dart) {
            hits += protocol.encode(toHitMessage(event.dart));
        }
    }
    expect(hits.starts_with("HIT 16 DOUBLE") && hits.find("HIT", 1) == std::string::npos,
           "a dart just inside the wire counts: " + hits);
}

void testNoiseIsNoRemoval()
{
    // One pixel that changed says nothing about a dart that was pulled out.
    const JpegSet pictures = load("empty");
    DartView view { *getModels()[0], decodeFrame({ pictures[0], {} }), decodeFrame({ pictures[0], {} }), {}, 0, {} };
    view.change.mask = cv::Mat1b::zeros(view.before.size());
    const cv::Point2d place = view.model.project(common::boardPositionAt(130, 0));
    // Only every other pixel is looked at.
    const cv::Point pixel(2 * cvRound(place.x / 2), 2 * cvRound(place.y / 2));
    view.change.mask(pixel) = 255;
    view.before.at<cv::Vec3b>(pixel) += cv::Vec3b(40, 40, 40);
    expect(findRemovedShare({ view }) == 0, "noise isn't a removed dart");
}

void testDiagnostics()
{
    const TemporaryFolder folder;
    for (int day = 10; day < 70; ++day) {
        std::filesystem::create_directories(folder.getPath() / ("2020-01-" + std::to_string(day) + "_00-00-00"));
    }
    std::filesystem::create_directories(folder.getPath() / "somebody else's");

    Scene scene;
    scene.show("empty");
    scene.show(addSpots("empty"), 4000); // stays until it is given up
    expect(scene.getEvents().size() == 1 && !scene.getEvents()[0].problem.empty(), "there is a reason");
    if (scene.getEvents().empty()) {
        return;
    }
    Logger logger(LogLevel::Error, false);
    saveDiagnostics(scene.getEvents()[0], folder.getPath(), logger);

    int cases = 0;
    for (const auto &entry : std::filesystem::directory_iterator(folder.getPath())) {
        const std::string name = entry.path().filename().string();
        ++cases;
        if (!name.starts_with("2020") && name != "somebody else's") {
            const cv::Mat picture = cv::imread((entry.path() / "camera3-after.jpg").string());
            expect(picture.cols == 1280 && std::filesystem::exists(entry.path() / "camera1-before.jpg"),
                   "the pictures are saved");
            expect(readFile(entry.path() / "description.txt").starts_with("Not recognized: "), "with a description");
        }
    }
    expect(cases == 61 && !std::filesystem::exists(folder.getPath() / "2020-01-10_00-00-00"),
           "only the oldest case is deleted");
    expect(std::filesystem::exists(folder.getPath() / "somebody else's"), "and nothing else");
}

void testDetector(bool startInTheDark)
{
    std::vector<std::shared_ptr<PictureCamera::Control>> controls;
    std::vector<std::unique_ptr<CameraSource>> sources;
    for (std::size_t i = 0; i < kCameras; ++i) {
        controls.push_back(std::make_shared<PictureCamera::Control>());
        sources.push_back(std::make_unique<PictureCamera>(controls.back(), "cam" + std::to_string(i + 1)));
    }
    const auto show = [&controls](const std::string &name) {
        const JpegSet pictures = load(name);
        for (std::size_t i = 0; i < kCameras; ++i) {
            controls[i]->show(pictures[i]);
        }
    };

    Logger logger(LogLevel::Error, false);
    DartDetector detector(std::move(sources), logger);
    std::mutex mutex;
    std::vector<common::DeviceMessage> messages;
    detector.setMessageHandler([&](const common::DeviceMessage &message) {
        const std::lock_guard lock(mutex);
        messages.push_back(message);
    });
    const auto isLast = [&](std::size_t count, common::DeviceMessageType type) {
        const std::lock_guard lock(mutex);
        return messages.size() == count && messages.back().getType() == type;
    };

    if (startInTheDark) {
        const JpegSet dark = dim("empty", 0.06);
        for (std::size_t i = 0; i < kCameras; ++i) {
            controls[i]->show(dark[i]);
        }
        expect(detector.start(), "the detector starts in the dark");
        expect(waitUntil([&] { return isLast(1, common::DeviceMessageType::Problem); }, 60000), "and complains");
        std::this_thread::sleep_for(std::chrono::seconds(3));
        const auto problem = detector.getProblem();
        expect(isLast(1, common::DeviceMessageType::Problem) && problem && problem->getErrorCode() == 6,
               "once for all cameras");
        for (std::size_t i = 0; i < kCameras; ++i) {
            expect(!detector.getCalibration(i), "nothing is calibrated in the dark");
        }
    }
    show("empty");
    expect(startInTheDark || detector.start(), "the detector starts");
    expect(waitUntil([&] { return detector.isCalibrated(); }, 20000), "and calibrates itself");
    if (startInTheDark) {
        expect(waitUntil([&] { return isLast(2, common::DeviceMessageType::Ready); }), "and tells that it can see");
        const std::lock_guard lock(mutex);
        messages.clear();
    }
    expect(!detector.getProblem(), "nothing is wrong then");
    // Its first look at the empty board; there is no message for that.
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    show("d17");
    expect(waitUntil([&] { return isLast(1, common::DeviceMessageType::Hit); }, 10000), "a dart leads to a message");
    show("empty");
    expect(waitUntil([&] { return isLast(2, common::DeviceMessageType::Takeout); }, 10000), "and so does the takeout");
    detector.stop();
    expect(messages.size() == 2 && messages[0].getHitSector() == 17 && messages[0].getHitRing() == common::Ring::Double,
           "with the right field");
}

} // namespace

// The parts can run at the same time; without a name all of them run.
// Cameras with other resolutions (960x540, 1920x1080, 2560x1440): the
// same scenes, the same results.
void testOtherResolutions()
{
    for (const double scale : { 0.75, 1.5, 2.0 }) {
        gPictureScale = scale;
        testTwoRounds();
        testTwoCameras();
        testAllPulledAtOnce();
        // At 960x540 the other two cameras see too little of a dart at the
        // very edge (it is then reported as not recognized).
        if (scale >= 1) {
            testDartCloseToACamera();
        }
    }
    gPictureScale = 1;
}

int main(int argc, char *argv[])
{
    const std::string part = argc > 1 ? argv[1] : "";
    if (part.empty() || part == "rounds") {
        testTwoRounds();
        testTwoCameras();
        testDisturbances();
        testRemovedDart();
    }
    if (part.empty() || part == "removals") {
        testOnlyTheEmptyBoardEndsTheTurn();
        testSeveralRemoved();
        testNoFalseTakeout();
        testAllPulledAtOnce();
        testStainAfterPulling();
        testAlmostEmpty();
    }
    if (part.empty() || part == "light") {
        testLight();
        testFlickeringLight();
        testReplacedModel();
    }
    if (part.empty() || part == "unclear") {
        testUnrecognizedDart();
        testUnrecognizedDartIsReported();
        testDisturbedView();
        testNoiseIsNoRemoval();
        testDartAtTheWire();
        testDartCloseToACamera();
        testDiagnostics();
    }
    if (part.empty() || part == "resolutions") {
        testOtherResolutions();
    }
    if (part.empty() || part == "detector") {
        testDetector(false);
    }
    if (part.empty() || part == "dark") {
        testDetector(true);
    }
    return reportResult();
}

// Unit tests for detection/, with pictures from a recording: two rounds of
// real darts, some of them close to a wire or next to each other.

#include <array>
#include <cmath>
#include <iterator>
#include <mutex>
#include <optional>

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

JpegSet load(const std::string &name)
{
    JpegSet set;
    for (std::size_t i = 0; i < kCameras; ++i) {
        std::ifstream file(TEST_DATA_DIR "/darts/" + name + "-cam" + std::to_string(i + 1) + ".jpg", std::ios::binary);
        set[i].assign(std::istreambuf_iterator<char>(file), {});
        expect(!set[i].empty(), "test picture " + name + " can be read");
    }
    return set;
}

const std::array<std::optional<CameraModel>, kCameras> &getModels()
{
    static const auto models = [] {
        std::array<std::optional<CameraModel>, kCameras> result;
        const JpegSet empty = load("empty");
        for (std::size_t i = 0; i < kCameras; ++i) {
            const auto calibration = calibrateCamera(decodeFrame({ empty[i], {} })).calibration;
            expect(calibration.has_value(), "test cameras can be calibrated");
            if (calibration) {
                result[i] = calibration->model;
            }
        }
        return result;
    }();
    return models;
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
            }
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
                text.pop_back(); // the protocol's line end
            }
            text += "; ";
        }
        return text;
    }
    std::string show(const std::string &name, int milliseconds = 500) { return show(load(name), milliseconds); }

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
               && scene.getEvents()[0].dart.disagreement < 1,
           "all cameras agree");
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

void testLastingChange()
{
    JpegSet dimmed;
    JpegSet empty = load("empty");
    for (std::size_t i = 0; i < kCameras; ++i) {
        cv::imencode(".jpg", decodeFrame({ empty[i], {} }) * 0.6, dimmed[i]);
    }
    Scene scene;
    scene.show(empty);
    expectEvents(scene.show(dimmed, 6000), "unclear; ", "another light is accepted after a while, once");
    expectEvents(scene.show(dimmed, 1000), "", "and stays accepted");
}

void testDiagnostics()
{
    const TemporaryFolder folder;
    for (int day = 10; day < 40; ++day) {
        std::filesystem::create_directories(folder.getPath() / ("2020-01-" + std::to_string(day) + "_00-00-00"));
    }
    std::filesystem::create_directories(folder.getPath() / "somebody else's");

    Scene scene;
    scene.show("empty");
    scene.show("hand", 4000); // stays until it is given up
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
    expect(cases == 31 && !std::filesystem::exists(folder.getPath() / "2020-01-10_00-00-00"),
           "only the oldest case is deleted");
    expect(std::filesystem::exists(folder.getPath() / "somebody else's"), "and nothing else");
}

void testDetector()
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

    show("empty");
    expect(detector.start(), "the detector starts");
    expect(waitUntil([&] { return detector.isCalibrated(); }, 20000), "and calibrates itself");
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

int main()
{
    testTwoRounds();
    testTwoCameras();
    testDisturbances();
    testRemovedDart();
    testLastingChange();
    testDiagnostics();
    testDetector();
    return reportResult();
}

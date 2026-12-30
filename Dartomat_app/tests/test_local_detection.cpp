// Tests for device/LocalDetection, the detection running inside the app
// (all-in-one mode). A short recording is made from the detection's test
// pictures -- empty board, a dart in double 17, empty again -- and replayed
// through DeviceManager exactly like a board would deliver it. Only built
// with DARTOMAT_WITH_LOCAL_DETECTION. Plain executable, registered with CTest.

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include <QCoreApplication>
#include <QTemporaryDir>

#include "device/DeviceManager.h"
#include "device/LocalDetection.h"
#include "recording/RecordingWriter.h"
#include "tests/TestWait.h"

using namespace dartomat;
using device::DeviceConnectionState;
using device::DeviceManager;
using device::LocalDetection;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

constexpr int kCameras = 3;
constexpr int kFramesPerSecond = 10;
constexpr int kSecondsPerScene = 5;

std::vector<unsigned char> readFile(const std::filesystem::path &path)
{
    std::ifstream file(path, std::ios::binary);
    return { std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
}

// Writes a recording of the scenes (test picture names), each held for a
// few seconds. False if something went wrong.
bool makeRecording(const std::filesystem::path &folder, const std::vector<std::string> &scenes)
{
    detection::RecordingWriter writer;
    std::string error;
    if (!writer.open(folder, detection::CaptureConfig(), { "cam1", "cam2", "cam3" }, error)) {
        std::cerr << error << "\n";
        return false;
    }
    const auto start = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch());
    int frame = 0;
    for (const std::string &scene : scenes) {
        std::vector<std::vector<unsigned char>> pictures;
        for (int camera = 1; camera <= kCameras; ++camera) {
            pictures.push_back(readFile(std::filesystem::path(DARTOMAT_TEST_PICTURES)
                                        / (scene + "-cam" + std::to_string(camera) + ".jpg")));
            if (pictures.back().empty()) {
                std::cerr << "missing test picture " << scene << "\n";
                return false;
            }
        }
        for (int i = 0; i < kSecondsPerScene * kFramesPerSecond; ++i, ++frame) {
            for (int camera = 0; camera < kCameras; ++camera) {
                detection::Frame data;
                data.jpeg = pictures[camera];
                data.timestamp = start + std::chrono::microseconds(frame * 1000000 / kFramesPerSecond);
                writer.addFrame(camera, data);
            }
            // Gives the writer's thread time; its queue is limited.
            std::this_thread::sleep_for(std::chrono::milliseconds(3));
        }
    }
    writer.close();
    return writer.getError().empty() && writer.getDroppedFrames() == 0;
}

struct Hit
{
    int sector;
    core::Ring ring;
};

// A DeviceManager with only the local detection, plus everything it emitted.
struct Fixture
{
    LocalDetection *detection = new LocalDetection;
    DeviceManager manager { { detection } };

    std::vector<QBluetoothDeviceInfo> found;
    bool scanDone = false;
    std::vector<Hit> hits;
    int takeouts = 0;
    int capabilities = 0;
    std::vector<QString> transportErrors;

    Fixture()
    {
        detection->setEnabled(true); // the settings switch
        QObject::connect(&manager, &DeviceManager::deviceFound, [this](const QBluetoothDeviceInfo &d) { found.push_back(d); });
        QObject::connect(&manager, &DeviceManager::scanFinished, [this] { scanDone = true; });
        QObject::connect(&manager, &DeviceManager::hitReceived, [this](int s, core::Ring r) { hits.push_back({ s, r }); });
        QObject::connect(&manager, &DeviceManager::takeoutReceived, [this] { ++takeouts; });
        QObject::connect(&manager, &DeviceManager::capabilitiesReceived,
                         [this](const common::DeviceCapabilities &) { ++capabilities; });
        QObject::connect(&manager, &DeviceManager::transportError, [this](const QString &m) { transportErrors.push_back(m); });
    }

    bool scan()
    {
        found.clear();
        scanDone = false;
        manager.startScan();
        return waitFor([this] { return scanDone; });
    }
};

void testFoundOnlyWithSomethingToRun()
{
    Fixture f;
    expect(f.scan() && f.found.empty(), "without cameras or a recording a scan finds nothing");

    f.detection->setCameras({ QStringLiteral("0") });
    expect(f.scan() && f.found.empty(), "nor with a single camera");

    f.detection->setCameras({ QStringLiteral("0"), QStringLiteral("1") });
    expect(f.scan() && f.found.size() == 1 && LocalDetection::isLocalDetection(f.found.front())
               && f.found.front().name() == QStringLiteral("Cameras (local)"),
           "with two cameras it shows up as \"Cameras (local)\"");

    f.detection->setCameras({});
    f.detection->setReplayFolder(QStringLiteral("/some/recording"));
    expect(f.scan() && f.found.size() == 1, "and with a recording to play");

    f.detection->setEnabled(false);
    expect(f.scan() && f.found.empty(), "switched off in the settings, it isn't offered");
}

void testMissingRecording()
{
    Fixture f;
    f.detection->setReplayFolder(QStringLiteral("/no/such/recording"));
    f.manager.connectToDevice(LocalDetection::deviceInfo());
    expect(waitFor([&f] { return !f.transportErrors.empty(); }), "a missing recording is reported");
    expect(f.manager.getConnectionState() == DeviceConnectionState::Disconnected, "and nothing is connected");
}

void testReplayedDart()
{
    QTemporaryDir temporary;
    const std::filesystem::path folder = temporary.path().toStdString();
    const std::filesystem::path recording = folder / "recording";
    expect(makeRecording(recording, { "empty", "d17", "empty" }), "the recording is written");

    Fixture f;
    f.detection->setReplayFolder(QString::fromStdString(recording.string()));
    f.detection->setDataFolder(QString::fromStdString((folder / "data").string()));
    expect(f.scan() && f.found.size() == 1, "the recording is found");
    f.manager.connectToDevice(f.found.front());
    expect(waitFor([&f] { return f.manager.getConnectionState() == DeviceConnectionState::Connected; }),
           "it connects");
    expect(waitFor([&f] { return f.capabilities == 1; }), "and introduces itself like a board");

    const int sceneMs = kSecondsPerScene * 1000;
    expect(waitFor([&f] { return !f.hits.empty(); }, 3 * sceneMs), "the dart arrives");
    expect(waitFor([&f] { return f.takeouts == 1; }, 3 * sceneMs), "and then the takeout");
    expect(f.hits.size() == 1 && f.hits.front().sector == 17 && f.hits.front().ring == core::Ring::Double,
           "as double 17, once");
    expect(f.transportErrors.empty(), "without errors");
    expect(std::filesystem::exists(folder / "data" / "detection.log"), "the detection keeps a log");

    f.manager.disconnectFromDevice();
    expect(f.manager.getConnectionState() == DeviceConnectionState::Disconnected, "disconnecting stops it");
}


// The calibrate button: the detection starts afresh, as after connecting --
// whatever it thought about the board is forgotten (it could get stuck,
// waiting for a takeout that never came). The dart in the board then is part
// of the empty board, so pulling it is no takeout.
void testRecalibrateStartsAfresh()
{
    QTemporaryDir temporary;
    const std::filesystem::path folder = temporary.path().toStdString();
    const std::filesystem::path recording = folder / "recording";
    expect(makeRecording(recording, { "empty", "d17", "d17", "d17", "empty", "empty" }), "the recording is written");

    Fixture f;
    f.detection->setReplayFolder(QString::fromStdString(recording.string()));
    f.manager.connectToDevice(LocalDetection::deviceInfo());
    const int sceneMs = kSecondsPerScene * 1000;
    expect(waitFor([&f] { return !f.hits.empty(); }, 3 * sceneMs), "the dart arrives");
    expect(f.manager.sendMessage(common::DeviceMessage::calibrate()), "the calibrate command goes out");
    // Until the recording's end.
    waitFor([] { return false; }, 5 * sceneMs);
    expect(f.hits.size() == 1, "nothing else is reported as a dart");
    expect(f.takeouts == 0, "and pulling the dart that was in the board then is no takeout");
    expect(f.transportErrors.empty(), "without errors");
    f.manager.disconnectFromDevice();
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testFoundOnlyWithSomethingToRun();
    testMissingRecording();
    testReplayedDart();
    testRecalibrateStartsAfresh();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}

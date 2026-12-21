// Unit tests for recording/ -- what is written must come back unchanged.

#include <cmath>
#include <thread>
#include <vector>

#include <opencv2/imgcodecs.hpp>

#include "recording/Recording.h"
#include "recording/RecordingWriter.h"
#include "tests/TestSupport.h"
#include "vision/CameraGroup.h"

using namespace dartomat;
using namespace dartomat::detection;
using std::chrono::microseconds;
using std::chrono::milliseconds;

namespace {

constexpr int kFrames = 12;

microseconds now()
{
    return std::chrono::duration_cast<microseconds>(std::chrono::steady_clock::now().time_since_epoch());
}

// A real JPEG whose brightness tells which frame it is.
Frame makeFrame(int brightness, microseconds timestamp)
{
    Frame frame;
    cv::imencode(".jpg", cv::Mat(48, 64, CV_8UC3, cv::Scalar::all(brightness)), frame.jpeg);
    frame.timestamp = timestamp;
    return frame;
}

int brightnessOf(const Frame &frame)
{
    const cv::Mat picture = decodeFrame(frame);
    return picture.empty() ? -1 : picture.at<cv::Vec3b>(10, 10)[0];
}

// Two cameras, kFrames each, 10 ms apart, and two noted darts.
std::vector<Frame> record(const std::filesystem::path &folder)
{
    RecordingWriter writer;
    CaptureConfig capture;
    capture.width = 64;
    capture.height = 48;
    capture.exposure = 321;
    std::string error;
    expect(writer.open(folder, capture, { "left", "right side" }, error), "recording starts: " + error);

    std::vector<Frame> frames;
    const microseconds start = now();
    writer.addFrame(0, makeFrame(1, start - std::chrono::seconds(5)));
    for (int i = 0; i < kFrames; ++i) {
        frames.push_back(makeFrame(10 * (i + 1), start + milliseconds(10 * i)));
        writer.addFrame(0, frames.back());
        writer.addFrame(1, frames.back());
    }
    writer.addDart(common::DeviceMessage::hit(20, common::Ring::Treble));
    writer.addDart(common::DeviceMessage::hit(5, common::Ring::Single));
    expect(writer.removeLastDart(), "the last dart can be taken back");
    writer.addDart(common::DeviceMessage::takeout());
    writer.close();
    expect(writer.getError().empty() && writer.getDroppedFrames() == 0, "nothing went wrong");
    expect(writer.getWrittenBytes() > 0, "written bytes are counted");
    return frames;
}

void testRoundTrip()
{
    const TemporaryFolder folder;
    const std::vector<Frame> original = record(folder.getPath() / "a" / "b");

    Recording recording;
    std::string error;
    expect(loadRecording(folder.getPath() / "a" / "b", recording, error), "recording loads: " + error);
    expect(recording.capture.width == 64 && recording.capture.height == 48 && recording.capture.exposure == 321,
           "capture settings come back");
    expect(recording.cameraNames == std::vector<std::string> { "left", "right side" }, "camera names come back");
    expect(recording.darts.size() == 2 && recording.darts[0].message.getHitSector() == 20
               && recording.darts[0].message.getHitRing() == common::Ring::Treble
               && recording.darts[1].message.getType() == common::DeviceMessageType::Takeout,
           "noted darts come back, without the one taken back");

    auto cameras = createReplayCameras(recording, ReplaySpeed::AsFastAsPossible);
    expect(cameras.size() == 2 && cameras[1]->getName() == "right side", "one replay camera per camera");
    if (cameras.size() != 2) {
        return;
    }
    for (int round = 0; round < 2; ++round) {
        expect(cameras[1]->open(), "replay opens (again)");
        std::vector<Frame> frames;
        Frame frame;
        while (cameras[1]->read(frame)) {
            frames.push_back(frame);
        }
        expect(cameras[1]->isFinished(), "replay ends at the end");
        expect(frames.size() == original.size(), "frames from before the start are left out, the others complete");
        bool identical = frames.size() == original.size();
        for (std::size_t i = 0; identical && i < frames.size(); ++i) {
            identical = frames[i].jpeg == original[i].jpeg
                && frames[i].timestamp - frames[0].timestamp == original[i].timestamp - original[0].timestamp;
        }
        expect(identical, "pictures and time intervals are identical");
        cameras[1]->close();
    }
    expect(std::abs(brightnessOf(original[4]) - 50) <= 2, "frames decode");
    expect(decodeFrame(Frame { { 1, 2, 3 }, microseconds(0) }).empty(), "damaged data decodes to nothing");
}

void testReplayInCameraGroup()
{
    const TemporaryFolder folder;
    record(folder.getPath());
    Recording recording;
    std::string error;
    loadRecording(folder.getPath(), recording, error);

    CameraGroup group(createReplayCameras(recording, ReplaySpeed::RealTime));
    expect(group.open().empty(), "replay cameras open");
    const auto begin = std::chrono::steady_clock::now();
    group.start();
    while (!group.isFinished() && std::chrono::steady_clock::now() - begin < std::chrono::seconds(5)) {
        std::this_thread::sleep_for(milliseconds(1));
    }
    const auto duration = std::chrono::steady_clock::now() - begin;
    group.stop();
    expect(group.isFinished(), "a replay finishes");
    expect(duration >= milliseconds(10 * (kFrames - 1)), "real time is respected");
    expect(group.getStats(0).frames == kFrames && group.getStats(1).frames == kFrames, "all frames are played");
}

void testProtectsExistingRecording()
{
    const TemporaryFolder folder;
    record(folder.getPath());
    const std::string before = readFile(folder.getPath() / "camera1.mjpeg");
    RecordingWriter writer;
    std::string error;
    expect(!writer.open(folder.getPath(), CaptureConfig(), { "x" }, error) && !error.empty(),
           "an existing recording isn't overwritten");
    expect(readFile(folder.getPath() / "camera1.mjpeg") == before, "its files are untouched");
}

void testCutShortRecording()
{
    const TemporaryFolder folder;
    record(folder.getPath());
    // Power loss: the last picture is incomplete, the last line cut off.
    const auto video = folder.getPath() / "camera1.mjpeg";
    std::filesystem::resize_file(video, std::filesystem::file_size(video) - 5);
    const auto index = folder.getPath() / "camera2.csv";
    std::filesystem::resize_file(index, std::filesystem::file_size(index) - 3);

    Recording recording;
    std::string error;
    expect(loadRecording(folder.getPath(), recording, error), "a recording cut short still loads: " + error);
    expect(recording.frames.size() == 2 && recording.frames[0].size() == kFrames - 1
               && recording.frames[1].size() == kFrames - 1,
           "only the damaged last frame is missing");
}

void testUnusableRecordings()
{
    const TemporaryFolder folder;
    Recording recording;
    std::string error;
    expect(!loadRecording(folder.getPath(), recording, error) && !error.empty(), "an empty folder is no recording");

    record(folder.getPath());
    writeFile(folder.getPath() / "darts.csv", "timestampUs,message\n100,HIT twenty\n");
    expect(!loadRecording(folder.getPath(), recording, error) && error.find("darts.csv") != std::string::npos,
           "unreadable notes are an error");
    std::filesystem::remove(folder.getPath() / "darts.csv");
    expect(loadRecording(folder.getPath(), recording, error) && recording.darts.empty(), "notes are optional");
    std::filesystem::remove(folder.getPath() / "camera2.csv");
    expect(!loadRecording(folder.getPath(), recording, error) && error.find("right side") != std::string::npos,
           "missing files are named");
}

} // namespace

int main()
{
    testRoundTrip();
    testReplayInCameraGroup();
    testProtectsExistingRecording();
    testCutShortRecording();
    testUnusableRecordings();
    return reportResult();
}

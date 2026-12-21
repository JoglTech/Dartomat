// dartomat-evaluate -- how well does the detection do on recordings?
//
//   dartomat-evaluate [--without <camera number>] <recording folder>...
//
// Runs the detection on each recording as fast as possible and compares it
// with what was noted while recording. Exits with 1 if anything differs.

#include <chrono>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "calibration/BoardCalibrator.h"
#include "detection/BoardWatcher.h"
#include "protocol/DartomatProtocol.h"
#include "recording/Recording.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

double toSeconds(std::chrono::microseconds time)
{
    return std::chrono::duration<double>(time).count();
}

std::string describe(BoardEventType type)
{
    switch (type) {
    case BoardEventType::Dart:
        return "(dart)";
    case BoardEventType::DartRemoved:
        return "(dart removed)";
    case BoardEventType::DartsRemoved:
        return "(darts removed)";
    case BoardEventType::DartFellOut:
        return "(dart fell out)";
    case BoardEventType::Takeout:
        return "(takeout)";
    case BoardEventType::Unclear:
        return "(unclear)";
    case BoardEventType::Disturbed:
        return "(disturbed)";
    case BoardEventType::TooDark:
        return "(too dark)";
    case BoardEventType::BrightAgain:
        return "(bright again)";
    case BoardEventType::Restless:
        return "(restless)";
    case BoardEventType::CalmAgain:
        return "(calm again)";
    case BoardEventType::Ready:
        return "(ready)";
    }
    return {};
}

struct Counts
{
    int right = 0;
    int wrong = 0;
    int missed = 0;
    int invented = 0;
};

std::vector<BoardEvent> detect(const Recording &recording, std::size_t ignoredCamera)
{
    std::vector<BoardEvent> events;
    auto cameras = createReplayCameras(recording, ReplaySpeed::AsFastAsPossible);
    BoardWatcher watcher(cameras.size());
    watcher.setEventHandler([&events](const BoardEvent &event) { events.push_back(event); });

    // Reads one frame ahead of each camera, to merge them by time.
    std::vector<Frame> next(cameras.size());
    std::vector<bool> calibrated(cameras.size(), false);
    for (std::size_t i = 0; i < cameras.size(); ++i) {
        if (i == ignoredCamera || !cameras[i]->open() || !cameras[i]->read(next[i])) {
            next[i].jpeg.clear();
        }
    }
    for (;;) {
        std::size_t earliest = cameras.size();
        for (std::size_t i = 0; i < next.size(); ++i) {
            if (!next[i].jpeg.empty() && (earliest == next.size() || next[i].timestamp < next[earliest].timestamp)) {
                earliest = i;
            }
        }
        if (earliest == cameras.size()) {
            return events;
        }
        if (!calibrated[earliest]) {
            if (const auto result = calibrateCamera(decodeFrame(next[earliest])); result.calibration) {
                calibrated[earliest] = true;
                watcher.setModel(earliest, result.calibration->model);
            }
        }
        watcher.addFrame(earliest, next[earliest]);
        if (!cameras[earliest]->read(next[earliest])) {
            next[earliest].jpeg.clear();
        }
    }
}

Counts compare(const Recording &recording, const std::vector<BoardEvent> &events)
{
    const common::DartomatProtocol protocol;
    Counts counts;
    const auto report = [&](const BoardEvent &event, const std::string &found, const std::string &verdict) {
        std::cout << std::fixed << std::setprecision(1) << std::setw(7) << toSeconds(event.timestamp) << " s  "
                  << std::left << std::setw(20) << found << std::right << std::setw(10) << verdict;
        if (event.type == BoardEventType::Dart || event.type == BoardEventType::DartRemoved) {
            std::cout << "   at (" << event.dart.position.x << ", " << event.dart.position.y << ") mm, "
                      << event.dart.wireDistance << " mm to a wire, " << event.dart.cameras << " cameras agree within "
                      << event.dart.disagreement << " mm";
        }
        std::cout << "\n";
    };

    // What was noted belongs to what happened since the note before.
    const std::string takeout = protocol.encode(common::DeviceMessage::takeout());
    std::size_t next = 0;
    const auto takeUntil = [&](std::chrono::microseconds time, const std::string &expected) {
        bool found = false;
        for (; next < events.size() && events[next].timestamp <= time; ++next) {
            const BoardEvent &event = events[next];
            if (event.type != BoardEventType::Dart && event.type != BoardEventType::Takeout) {
                report(event, describe(event.type), "");
                continue;
            }
            const std::string message =
                event.type == BoardEventType::Takeout ? takeout : protocol.encode(toHitMessage(event.dart));
            if (message == expected && !found) {
                ++counts.right;
                report(event, message, "right");
                found = true;
            } else if (!found && !expected.empty()
                       && (message == takeout) == (expected == takeout)) {
                ++counts.wrong;
                report(event, message, "WRONG, was " + expected);
                found = true;
            } else {
                ++counts.invented;
                report(event, message, "INVENTED");
            }
        }
        if (!found && !expected.empty()) {
            ++counts.missed;
            std::cout << std::setw(7) << toSeconds(time) << " s  " << expected << " MISSED\n";
        }
    };
    for (const RecordedDart &dart : recording.darts) {
        takeUntil(dart.timestamp, protocol.encode(dart.message));
    }
    takeUntil(std::chrono::microseconds::max(), {});
    return counts;
}

} // namespace

int main(int argc, char *argv[])
{
    int first = 1;
    std::size_t ignoredCamera = std::numeric_limits<std::size_t>::max();
    if (argc > 3 && std::string(argv[1]) == "--without") {
        ignoredCamera = static_cast<std::size_t>(std::atoi(argv[2]) - 1);
        first = 3;
    }
    if (argc <= first) {
        std::cerr << "Usage: dartomat-evaluate [--without <camera number>] <recording folder>...\n";
        return 2;
    }
    Counts total;
    for (int i = first; i < argc; ++i) {
        Recording recording;
        std::string error;
        if (!loadRecording(argv[i], recording, error)) {
            std::cerr << error << "\n";
            return 2;
        }
        std::cout << argv[i] << "\n";
        const auto begin = std::chrono::steady_clock::now();
        const std::vector<BoardEvent> events = detect(recording, ignoredCamera);
        const std::chrono::duration<double> duration = std::chrono::steady_clock::now() - begin;
        const Counts counts = compare(recording, events);
        std::cout << "  " << std::setprecision(1) << duration.count() << " s of computing\n";
        total.right += counts.right;
        total.wrong += counts.wrong;
        total.missed += counts.missed;
        total.invented += counts.invented;
    }
    std::cout << "\n" << total.right << " right, " << total.wrong << " wrong, " << total.missed << " missed, "
              << total.invented << " invented\n";
    return total.wrong + total.missed + total.invented == 0 ? 0 : 1;
}

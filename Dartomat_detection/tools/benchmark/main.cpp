// dartomat-benchmark -- is this computer fast enough for the detection?
//
//   dartomat-benchmark <recording folder>...
//
// Runs the detection on recordings as fast as possible, like
// dartomat-evaluate, but measures instead of comparing: how long watching a
// frame takes (it happens for every frame of every camera), how long a dart
// or a takeout takes to evaluate, calibrating a camera, and the memory used.
// From that it tells whether this computer keeps up. Run on a Pi 5, it also
// estimates a Pi 4 and a Pi Zero 2 W from their usual speed.

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include <sys/resource.h>

#include "calibration/BoardCalibrator.h"
#include "detection/BoardWatcher.h"
#include "recording/Recording.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

using Clock = std::chrono::steady_clock;

// The deliberate wait for a dart to come to rest (kRestTime in BoardWatcher).
constexpr double kRestWaitMs = 250;

struct Measurements
{
    std::vector<double> watching; // ms per frame without an evaluation
    std::vector<double> darts; // ms per frame that ended with a dart
    std::vector<double> takeouts;
    std::vector<double> otherEvaluations; // something changed, but no dart or takeout came of it
    std::vector<double> calibrations; // ms per camera
    double recordedSeconds = 0;
    std::size_t cameras = 0;
    double framesPerSecond = 0;
};

double milliseconds(Clock::duration duration)
{
    return std::chrono::duration<double, std::milli>(duration).count();
}

double percentile(std::vector<double> values, double share)
{
    if (values.empty()) {
        return 0;
    }
    std::sort(values.begin(), values.end());
    const auto index = static_cast<std::size_t>(share * static_cast<double>(values.size() - 1) + 0.5);
    return values[std::min(index, values.size() - 1)];
}

double mean(const std::vector<double> &values)
{
    double sum = 0;
    for (double value : values) {
        sum += value;
    }
    return values.empty() ? 0 : sum / static_cast<double>(values.size());
}

// Peak memory of this process, in MB.
double peakMemory()
{
    rusage usage {};
    getrusage(RUSAGE_SELF, &usage);
#ifdef __APPLE__
    return static_cast<double>(usage.ru_maxrss) / (1024.0 * 1024.0); // bytes
#else
    return static_cast<double>(usage.ru_maxrss) / 1024.0; // kilobytes
#endif
}

std::string machineName()
{
    std::ifstream model("/proc/device-tree/model");
    std::string name;
    if (model && std::getline(model, name, '\0') && !name.empty()) {
        return name;
    }
#ifdef __APPLE__
    return "Mac";
#else
    return "unknown computer";
#endif
}

void measure(const Recording &recording, Measurements &result)
{
    auto cameras = createReplayCameras(recording, ReplaySpeed::AsFastAsPossible);
    BoardWatcher watcher(cameras.size());
    int dartEvents = 0;
    int takeoutEvents = 0;
    int otherEvents = 0;
    watcher.setEventHandler([&](const BoardEvent &event) {
        if (event.type == BoardEventType::Dart) {
            ++dartEvents;
        } else if (event.type == BoardEventType::Takeout) {
            ++takeoutEvents;
        } else {
            ++otherEvents;
        }
    });

    std::vector<Frame> next(cameras.size());
    std::vector<bool> calibrated(cameras.size(), false);
    for (std::size_t i = 0; i < cameras.size(); ++i) {
        if (!cameras[i]->open() || !cameras[i]->read(next[i])) {
            next[i].jpeg.clear();
        }
    }
    std::chrono::microseconds first { -1 };
    std::chrono::microseconds last { 0 };
    for (;;) {
        std::size_t earliest = cameras.size();
        for (std::size_t i = 0; i < next.size(); ++i) {
            if (!next[i].jpeg.empty() && (earliest == next.size() || next[i].timestamp < next[earliest].timestamp)) {
                earliest = i;
            }
        }
        if (earliest == cameras.size()) {
            break;
        }
        const Frame &frame = next[earliest];
        if (first.count() < 0) {
            first = frame.timestamp;
        }
        last = std::max(last, frame.timestamp);
        if (!calibrated[earliest]) {
            const auto begin = Clock::now();
            const auto calibration = calibrateCamera(decodeFrame(frame));
            if (calibration.calibration) {
                result.calibrations.push_back(milliseconds(Clock::now() - begin));
                calibrated[earliest] = true;
                watcher.setModel(earliest, calibration.calibration->model);
            }
        }

        const int darts = dartEvents;
        const int takeouts = takeoutEvents;
        const int others = otherEvents;
        const auto begin = Clock::now();
        watcher.addFrame(earliest, frame);
        const double time = milliseconds(Clock::now() - begin);
        if (dartEvents != darts) {
            result.darts.push_back(time);
        } else if (takeoutEvents != takeouts) {
            result.takeouts.push_back(time);
        } else if (otherEvents != others || time > std::max(3.0, 5 * percentile(result.watching, 0.5))) {
            result.otherEvaluations.push_back(time); // a check without a result, or the start
        } else {
            result.watching.push_back(time);
        }

        if (!cameras[earliest]->read(next[earliest])) {
            next[earliest].jpeg.clear();
        }
    }
    result.recordedSeconds += std::chrono::duration<double>(last - first).count();
    result.cameras = std::max(result.cameras, cameras.size());
    result.framesPerSecond = std::max(result.framesPerSecond, static_cast<double>(recording.capture.framesPerSecond));
}

const char *rate(bool good, bool acceptable)
{
    return good ? "good" : acceptable ? "tight" : "too slow";
}

struct Verdict
{
    double load; // share of one core for watching
    double dartLatency; // ms from a dart at rest to its message
    double catchUp; // ms to work off the frames that queued up meanwhile; negative: never
};

// `slower`: how many times slower than the measured computer.
Verdict judge(const Measurements &m, double slower)
{
    const double framesPerSecond = m.framesPerSecond * static_cast<double>(m.cameras);
    const double watch = mean(m.watching) * slower;
    const double evaluation = percentile(m.darts, 0.5) * slower;
    Verdict verdict {};
    verdict.load = watch * framesPerSecond / 1000.0;
    verdict.dartLatency = kRestWaitMs + evaluation;
    // While a dart is evaluated, frames queue up (at most 1 s per camera);
    // working them off takes longer the busier the watching is.
    verdict.catchUp = verdict.load < 1 ? evaluation * verdict.load / (1 - verdict.load) : -1;
    return verdict;
}

void printVerdict(const std::string &name, const Verdict &verdict)
{
    std::cout << std::fixed << std::setprecision(0) << "  " << std::left << std::setw(26) << name << std::right
              << "watching " << std::setw(4) << verdict.load * 100 << " % of a core ("
              << rate(verdict.load < 0.6, verdict.load < 0.9) << "), dart at rest -> message " << std::setw(5)
              << verdict.dartLatency << " ms ("
              << rate(verdict.dartLatency < 600, verdict.dartLatency < 1000) << ")";
    if (verdict.catchUp < 0) {
        std::cout << ", can't keep up with the cameras";
    }
    std::cout << "\n";
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 2) {
        std::cerr << "Usage: dartomat-benchmark <recording folder>...\n";
        return 2;
    }

    Measurements m;
    for (int i = 1; i < argc; ++i) {
        Recording recording;
        std::string error;
        if (!loadRecording(argv[i], recording, error)) {
            std::cerr << error << "\n";
            return 2;
        }
        std::cout << "Measuring " << argv[i] << " ...\n" << std::flush;
        measure(recording, m);
    }
    if (m.watching.empty() || m.darts.empty()) {
        std::cerr << "The recordings need darts in them to measure anything.\n";
        return 2;
    }

    const std::string machine = machineName();
    std::cout << std::fixed << std::setprecision(1) << "\nComputer: " << machine << ", "
              << std::thread::hardware_concurrency() << " cores\n"
              << "Recorded: " << m.recordedSeconds << " s, " << m.cameras << " cameras at " << std::setprecision(0)
              << m.framesPerSecond << " fps\n\n";

    std::cout << std::setprecision(1) << "Watching a frame (every frame of every camera):\n"
              << "  mean " << mean(m.watching) << " ms, 99 % within " << percentile(m.watching, 0.99) << " ms ("
              << m.watching.size() << " frames)\n"
              << "Evaluating a dart:\n"
              << "  median " << percentile(m.darts, 0.5) << " ms, slowest " << percentile(m.darts, 1.0) << " ms ("
              << m.darts.size() << " darts)\n";
    if (!m.takeouts.empty()) {
        std::cout << "Evaluating a takeout:\n  median " << percentile(m.takeouts, 0.5) << " ms, slowest "
                  << percentile(m.takeouts, 1.0) << " ms (" << m.takeouts.size() << ")\n";
    }
    if (!m.otherEvaluations.empty()) {
        std::cout << "Other evaluations (light, hands, routine checks):\n  median "
                  << percentile(m.otherEvaluations, 0.5) << " ms, slowest " << percentile(m.otherEvaluations, 1.0)
                  << " ms (" << m.otherEvaluations.size() << ")\n";
    }
    if (!m.calibrations.empty()) {
        std::cout << "Calibrating a camera (at the start, and as a check after every takeout, on another thread):\n"
                  << "  median " << percentile(m.calibrations, 0.5) << " ms\n";
    }
    std::cout << "Peak memory: " << std::setprecision(0) << peakMemory() << " MB\n\n";

    std::cout << "Verdict (a dart at rest -> message: " << kRestWaitMs
              << " ms waiting for rest + evaluating; camera, Bluetooth and app come on top):\n";
    const Verdict here = judge(m, 1);
    printVerdict("this computer", here);

    if (machine.find("Raspberry Pi 5") != std::string::npos) {
        // Single-core speed relative to a Pi 5 (Cortex-A76, 2.4 GHz), from
        // common benchmarks: a Pi 4 (A72, 1.5-1.8 GHz) about 2.5-3 times
        // slower, a Pi Zero 2 W (A53, 1 GHz) about 5-7 times. Rough: decoding
        // pictures and OpenCV may fare differently.
        std::cout << "\nRough estimate for other Pis (from their usual speed compared to a Pi 5):\n";
        printVerdict("Pi 4 (2.5x slower)", judge(m, 2.5));
        printVerdict("Pi 4 (3x slower)", judge(m, 3));
        printVerdict("Pi Zero 2 W (5x slower)", judge(m, 5));
        printVerdict("Pi Zero 2 W (7x slower)", judge(m, 7));
        std::cout << "  Also: a Pi Zero 2 W has 512 MB of memory and a single USB 2.0 port; three cameras need a hub\n"
                     "  and may not all get enough USB bandwidth. A Pi 4 has the same ports as a Pi 5.\n";
    }
    return 0;
}

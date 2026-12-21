#ifndef DARTOMAT_DETECTION_RECORDING_RECORDING_H
#define DARTOMAT_DETECTION_RECORDING_RECORDING_H

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#include "config/DetectorConfig.h"
#include "protocol/DeviceMessage.h"
#include "vision/CameraSource.h"

namespace dartomat::detection {

// A recording is a folder with
//
//   recording.json   format version, capture settings, camera names
//   camera1.mjpeg    the JPEG frames of the first camera one after another
//                    (video players can show it)
//   camera1.csv      one line per frame: offset,size,timestamp in µs
//   camera2...       the same for every further camera
//   darts.csv        what was really thrown: timestamp in µs,protocol line
//
// Timestamps count from the start of the recording. A dart's timestamp is
// when it was typed in, i.e. some time after it hit the board.
inline constexpr int kRecordingVersion = 1;

std::filesystem::path recordingVideoPath(const std::filesystem::path &folder, std::size_t camera);
std::filesystem::path recordingIndexPath(const std::filesystem::path &folder, std::size_t camera);

struct RecordedDart
{
    std::chrono::microseconds timestamp;
    common::DeviceMessage message;
};

struct RecordedFrameEntry
{
    std::uint64_t offset;
    std::uint64_t size;
    std::chrono::microseconds timestamp;
};

struct Recording
{
    std::filesystem::path folder;
    CaptureConfig capture;
    std::vector<std::string> cameraNames;
    std::vector<std::vector<RecordedFrameEntry>> frames; // per camera
    std::vector<RecordedDart> darts;
};

// Reads everything but the pictures. A recording cut short by a crash or
// power loss is fine: incomplete frames at the end are left out.
bool loadRecording(const std::filesystem::path &folder, Recording &recording, std::string &error);

enum class ReplaySpeed
{
    RealTime,
    AsFastAsPossible
};

// One camera per recorded camera, usable wherever live ones are.
std::vector<std::unique_ptr<CameraSource>> createReplayCameras(const Recording &recording, ReplaySpeed speed);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_RECORDING_RECORDING_H

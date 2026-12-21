#include "vision/LiveCamera.h"

#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <system_error>

namespace dartomat::detection {

namespace {

#ifdef __linux__
constexpr bool kSupported = true;
#else
constexpr bool kSupported = false;
#endif

// V4L2_CID_EXPOSURE_AUTO: 1 = manual, 3 = automatic (aperture priority).
constexpr double kManualExposure = 1;
constexpr double kAutomaticExposure = 3;

} // namespace

LiveCamera::LiveCamera(const CameraConfig &camera, const CaptureConfig &capture, Logger &logger)
    : mCamera(camera)
    , mCapture(capture)
    , mLogger(logger)
    , mFailureReported(false)
{
}

std::string LiveCamera::getName() const
{
    return mCamera.name;
}

bool LiveCamera::open()
{
    close();
    if (!kSupported) {
        reportFailure("live cameras are supported on Linux only so far");
        return false;
    }

    std::error_code error;
    const std::string device = std::filesystem::canonical(mCamera.path, error).string();
    if (error) {
        reportFailure("not found at " + mCamera.path);
        return false;
    }
    if (!mDevice.open(device, cv::CAP_V4L2)) {
        reportFailure(device + " can't be opened. Is another program using it?");
        return false;
    }

    // The format comes first, the possible sizes depend on it.
    setProperty(cv::CAP_PROP_FOURCC, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), "MJPEG format");
    setProperty(cv::CAP_PROP_FRAME_WIDTH, mCapture.width, "width");
    setProperty(cv::CAP_PROP_FRAME_HEIGHT, mCapture.height, "height");
    setProperty(cv::CAP_PROP_FPS, mCapture.framesPerSecond, "frame rate");
    // The manual values are locked while the automatics are on.
    setProperty(cv::CAP_PROP_AUTO_EXPOSURE, kManualExposure, "manual exposure");
    setProperty(cv::CAP_PROP_EXPOSURE, mCapture.exposure, "exposure");
    setProperty(cv::CAP_PROP_AUTO_WB, 0, "manual white balance");
    setProperty(cv::CAP_PROP_WB_TEMPERATURE, mCapture.whiteBalance, "white balance");
    // Hand out the JPEG data itself. Last, because the settings above reset it.
    setProperty(cv::CAP_PROP_CONVERT_RGB, 0, "raw JPEG output");

    mFailureReported = false;
    mLogger.info("Camera \"" + mCamera.name + "\" opened: " + device);
    return true;
}

void LiveCamera::close()
{
    if (mDevice.isOpened()) {
        // The camera remembers its settings; leave it to other programs the
        // way it was found.
        mDevice.set(cv::CAP_PROP_AUTO_EXPOSURE, kAutomaticExposure);
        mDevice.set(cv::CAP_PROP_AUTO_WB, 1);
    }
    mDevice.release();
}

bool LiveCamera::read(Frame &frame)
{
    cv::Mat data;
    if (!mDevice.isOpened() || !mDevice.read(data) || data.empty()) {
        return false;
    }
    // Driver time of the frame, on Linux the same clock as steady_clock.
    // Must be fetched per frame, waiting threads would distort "now".
    const double milliseconds = mDevice.get(cv::CAP_PROP_POS_MSEC);
    frame.timestamp = std::chrono::microseconds(std::llround(milliseconds * 1000.0));
    frame.jpeg.assign(data.datastart, data.dataend);
    return true;
}

void LiveCamera::reportFailure(const std::string &problem)
{
    if (!mFailureReported) {
        mFailureReported = true;
        mLogger.error("Camera \"" + mCamera.name + "\": " + problem);
    }
}

void LiveCamera::setProperty(int property, double value, const std::string &description)
{
    if (!mDevice.set(property, value)) {
        mLogger.warning("Camera \"" + mCamera.name + "\" refuses the setting: " + description);
    }
}

std::vector<std::unique_ptr<CameraSource>> createLiveCameras(const DetectorConfig &config, Logger &logger)
{
#ifdef __linux__
    // How many seconds OpenCV waits for a frame before giving up. Its default
    // of 10 would delay noticing a dead camera and stopping the program.
    ::setenv("OPENCV_VIDEOIO_V4L_SELECT_TIMEOUT", "2", 0);
#endif

    std::vector<std::unique_ptr<CameraSource>> cameras;
    for (const CameraConfig &camera : config.cameras) {
        if (camera.enabled) {
            cameras.push_back(std::make_unique<LiveCamera>(camera, config.capture, logger));
        }
    }
    return cameras;
}

} // namespace dartomat::detection

#ifndef DARTOMAT_DETECTION_VISION_LIVECAMERA_H
#define DARTOMAT_DETECTION_VISION_LIVECAMERA_H

#include <memory>
#include <vector>

#include <opencv2/videoio.hpp>

#include "config/DetectorConfig.h"
#include "logging/Logger.h"
#include "vision/CameraSource.h"

namespace dartomat::detection {

// A USB webcam, delivering JPEG pictures. On Linux via V4L2 as MJPEG, with
// exposure and white balance fixed as configured; on macOS and Windows via
// the system's own camera interface, exposure and white balance automatic.
class LiveCamera : public CameraSource
{
public:
    // The logger must outlive the camera.
    LiveCamera(const CameraConfig &camera, const CaptureConfig &capture, Logger &logger);

    std::string getName() const override;
    bool open() override;
    void close() override;
    bool read(Frame &frame) override;

private:
    void reportFailure(const std::string &problem);
    void setProperty(int property, double value, const std::string &description);

    CameraConfig mCamera;
    CaptureConfig mCapture;
    Logger &mLogger;
    cv::VideoCapture mDevice;
    // While a camera is gone, open() is retried every second; log it once.
    bool mFailureReported;
};

// One LiveCamera per enabled camera.
std::vector<std::unique_ptr<CameraSource>> createLiveCameras(const DetectorConfig &config, Logger &logger);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_LIVECAMERA_H

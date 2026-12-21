#include "vision/Frame.h"

#include <opencv2/imgcodecs.hpp>

namespace dartomat::detection {

cv::Mat decodeFrame(const Frame &frame)
{
    if (frame.jpeg.empty()) {
        return cv::Mat();
    }
    return cv::imdecode(frame.jpeg, cv::IMREAD_COLOR);
}

} // namespace dartomat::detection

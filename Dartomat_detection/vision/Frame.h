#ifndef DARTOMAT_DETECTION_VISION_FRAME_H
#define DARTOMAT_DETECTION_VISION_FRAME_H

#include <chrono>
#include <vector>

#include <opencv2/core/mat.hpp>

namespace dartomat::detection {

// One picture exactly as the camera delivered it. It stays compressed until
// somebody needs the pixels, so recording costs next to nothing and a
// replay sees the very same data.
struct Frame
{
    std::vector<unsigned char> jpeg;
    // When it was taken. Live: the steady clock; replay: since the start of
    // the recording. Comparable between the cameras of one source either way.
    std::chrono::microseconds timestamp { 0 };
};

// Decodes to 8-bit BGR; empty if the data is damaged.
cv::Mat decodeFrame(const Frame &frame);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_FRAME_H

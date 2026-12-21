#ifndef DARTOMAT_DETECTION_DETECTION_PICTURECHANGE_H
#define DARTOMAT_DETECTION_DETECTION_PICTURECHANGE_H

#include <opencv2/core/mat.hpp>

#include "calibration/CameraModel.h"

namespace dartomat::detection {

// The part of the picture that shows the board and the space up to this
// height (mm) in front of it. Shrunk by the given factor.
cv::Mat1b findBoardRegion(const CameraModel &model, double height, int reduction = 1);

// Enough to contain a dart in the board, but not much of the room.
inline constexpr double kDartSpace = 150; // mm

// Where two pictures (BGR) differ within the region, without noise.
struct PictureChange
{
    cv::Mat1b mask;
    int pixels = 0;
};

PictureChange comparePictures(const cv::Mat &before, const cv::Mat &after, const cv::Mat1b &region);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_PICTURECHANGE_H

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

// A number of pixels in a picture of this size, as it would be at 1280x720
// (see getPixelScale()).
int toReferenceArea(int pixels, const cv::Size &pictureSize);

// The brightness (0 to 255) of the white beds, roughly.
int findWhiteLevel(const cv::Mat &picture, const cv::Mat1b &region);

// Below this nothing is calibrated or detected; darts are still found at 40.
inline constexpr int kMinWhiteLevel = 25;

// The first picture (BGR) in the light of the second one, so that a lamp
// or the sun doesn't look like a change of the board.
cv::Mat matchBrightness(const cv::Mat &picture, const cv::Mat &target, const cv::Mat1b &region);

// Where two pictures (BGR) differ within the region, without noise.
struct PictureChange
{
    cv::Mat1b mask;
    int pixels = 0;
};

PictureChange comparePictures(const cv::Mat &before, const cv::Mat &after, const cv::Mat1b &region);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_PICTURECHANGE_H

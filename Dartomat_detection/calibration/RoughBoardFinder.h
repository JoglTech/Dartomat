#ifndef DARTOMAT_DETECTION_CALIBRATION_ROUGHBOARDFINDER_H
#define DARTOMAT_DETECTION_CALIBRATION_ROUGHBOARDFINDER_H

#include <vector>

#include <opencv2/core/mat.hpp>

#include "calibration/CameraModel.h"

namespace dartomat::detection {

// Where the wires between the sectors meet. Works with a dart in the bull
// and at any brightness.
cv::Point2d findBoardCenter(const cv::Mat &picture);

// As floating-point BGR with the white beds at a fixed brightness and
// without a colour cast, so the same thresholds fit every picture.
cv::Mat balanceColors(const cv::Mat &picture, const cv::Point2d &center);

// Possible views of the board, from the ellipses that its coloured rings
// form in the picture; the 20 is not known yet. Which one is right shows
// when they are refined.
std::vector<CameraModel> findRoughModels(const cv::Mat &balancedPicture, const cv::Point2d &center);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_ROUGHBOARDFINDER_H

#ifndef DARTOMAT_DETECTION_CALIBRATION_BOARDOVERLAY_H
#define DARTOMAT_DETECTION_CALIBRATION_BOARDOVERLAY_H

#include <opencv2/core/mat.hpp>

#include "calibration/CameraModel.h"

namespace dartomat::detection {

// Draws rings, sectors and their numbers where the model has them, to check
// a calibration by eye. The original picture stays as it is.
cv::Mat drawBoardOverlay(const cv::Mat &picture, const CameraModel &model);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_BOARDOVERLAY_H

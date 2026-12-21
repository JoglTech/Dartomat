#ifndef DARTOMAT_DETECTION_CALIBRATION_NUMBERRING_H
#define DARTOMAT_DETECTION_CALIBRATION_NUMBERRING_H

#include <opencv2/core/mat.hpp>

#include "calibration/CameraModel.h"

namespace dartomat::detection {

struct NumberRingReading
{
    int steps = 0; // the 20 is this many sectors clockwise from where the model has it
    // How much better this fits than the next best; close to 0 = guessed.
    double certainty = 0;
};

// Finds the 20 by reading the number ring. The model must fit except that
// it may be turned by an even number of sectors: black and white beds
// alternate, so everything else about the board looks the same then. All
// 20 numbers are compared together, so some may be hidden by darts.
NumberRingReading readNumberRing(const cv::Mat &picture, const CameraModel &model);

// One number as it looks on the ring, 1 pixel per millimetre, light on
// dark. Upright means readable from outside the board's center.
cv::Mat drawRingNumber(int number, bool upright);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_NUMBERRING_H

#ifndef DARTOMAT_DETECTION_CALIBRATION_BOARDCALIBRATOR_H
#define DARTOMAT_DETECTION_CALIBRATION_BOARDCALIBRATOR_H

#include <optional>
#include <string>

#include <opencv2/core/mat.hpp>

#include "calibration/CameraModel.h"

namespace dartomat::detection {

struct CameraCalibration
{
    CameraModel model;
    // How well the model matches the picture: typical distance between a
    // wire or ring and where the model has it.
    double errorPixels = 0;
    double errorMillimetres = 0;
    double visibleShare = 0; // of the board's edges; the rest is hidden or unclear
    double numberCertainty = 0; // see NumberRingReading
};

struct CalibrationResult
{
    std::optional<CameraCalibration> calibration;
    std::string problem; // why there is none
    bool tooDark = false; // that is the problem
    bool moved = false; // the camera had another calibration before (see AutoCalibration::verify())
};

// Works out from a single picture of the board (BGR) where the camera is,
// including which sector is the 20. Nobody has to align or mark anything:
// the board's own rings, wires and numbers serve as the target. Darts in
// the board don't matter as long as most of it can be seen.
CalibrationResult calibrateCamera(const cv::Mat &picture);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_BOARDCALIBRATOR_H

#ifndef DARTOMAT_DETECTION_CALIBRATION_MODELFITTER_H
#define DARTOMAT_DETECTION_CALIBRATION_MODELFITTER_H

#include <vector>

#include "calibration/CameraModel.h"

namespace dartomat::detection {

// Edges don't appear exactly where the board's measures say: the coloured
// beds reach a little under the wires, and a wire is seen at its dark side.
// Both effects are the same all over the board, so they are measured along.
enum class EdgeKind
{
    None, // exactly known point
    Ring,
    Wire
};

// "This point of the board is seen here", at least along one direction of
// the picture (along an edge nothing can be measured).
struct Observation
{
    common::BoardPosition board;
    cv::Point2d pixel;
    cv::Point2d direction; // in the picture, length 1
    EdgeKind kind = EdgeKind::None;
    cv::Point2d shift; // on the board, length 1: which way this edge may be displaced
};

struct FittedModel
{
    CameraModel camera;
    double ringShift = 0; // mm
    double wireShift = 0; // mm

    // Distance between the model and the observation, in pixels.
    double getError(const Observation &observation) const;
};

// How much about the lens is worked out along with everything else.
enum class LensDetail
{
    None,
    Rough, // one value for the distortion
    Fine
};

// Improves the model until it matches the observations as well as possible.
// Observations that are far off (darts, reflections) have little influence.
void fitModel(FittedModel &model, const std::vector<Observation> &observations, LensDetail detail);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_MODELFITTER_H

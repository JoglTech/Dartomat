#ifndef DARTOMAT_DETECTION_DETECTION_DARTFINDER_H
#define DARTOMAT_DETECTION_DETECTION_DARTFINDER_H

#include <optional>
#include <string>
#include <vector>

#include <opencv2/core/mat.hpp>

#include "board/BoardGeometry.h"
#include "calibration/CameraModel.h"
#include "detection/PictureChange.h"

namespace dartomat::detection {

// What one camera saw before and after a dart arrived (BGR).
struct DartView
{
    CameraModel model;
    cv::Mat before;
    cv::Mat after;
    PictureChange change; // between the two
    std::size_t camera = 0;
    // The darts that were in the board already (before), if known.
    cv::Mat1b otherDarts;
    // findBedMap() of the model, if at hand; otherwise it is worked out.
    cv::Mat1b beds;
};

struct FoundDart
{
    // Where it went into the board, in the measures of a standard board
    // (see CameraModel::toStandardBoard()).
    common::BoardPosition position;
    // Its axis: how far it leads sideways per millimetre away from the board.
    cv::Vec2d slope;
    int cameras = 0; // how many of them saw it clearly
    double disagreement = 0; // mm, between those cameras
    double wireDistance = 0; // mm, to the nearest border that changes the score
    bool removed = false; // it was there before and is gone now
};

// More changed pixels on the board than this in one camera are no dart (in
// a picture of 1280x720; see toReferenceArea()).
inline constexpr int kMaxDartPixels = 14000;
// Except in the one camera the dart is close to: there it may cover up to
// this (measured: 14000-19400 at the edge next to a camera). That camera is
// then left out, the other two suffice.
inline constexpr int kMaxNearDartPixels = 2 * kMaxDartPixels;

// Whether the change may be one dart by its size: no camera above
// kMaxNearDartPixels and at most one above kMaxDartPixels.
bool isDartSized(const std::vector<DartView> &views);

// Finds the one dart that was added or removed between the pictures.
//
// Each camera shows the dart's axis as a line, and thereby a plane in space
// that contains the axis; the planes of two or more cameras intersect in
// the axis itself, which leads to the point where it meets the board. The
// tip needn't be visible for that. Returns nothing if the change doesn't
// look like exactly one dart in at least two cameras; the problem then says
// why, for the log. A camera that sees the dart mostly in front of or
// behind another one, or too large because it is close, is left out if the
// other two suffice.
std::optional<FoundDart> findDart(const std::vector<DartView> &views, std::string *problem = nullptr);

// Whether things appeared on the board (0) or disappeared from it (1). The
// empty board's black and white beds are known, so the picture that deviates
// more from them where something changed is the one with the darts.
double findRemovedShare(const std::vector<DartView> &views);

// Which bed of the board each pixel shows, for findRemovedShare(), at half
// the size of the picture: 1 a white single bed, 2 a black one, 0 anything
// else (or too close to a wire). Takes a while; it only changes with the
// model.
cv::Mat1b findBedMap(const CameraModel &model);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_DARTFINDER_H

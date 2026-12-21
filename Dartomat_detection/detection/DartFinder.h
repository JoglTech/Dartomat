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
};

struct FoundDart
{
    common::BoardPosition position; // where it went into the board
    // Its axis: how far it leads sideways per millimetre away from the board.
    cv::Vec2d slope;
    int cameras = 0; // how many of them saw it clearly
    double disagreement = 0; // mm, between those cameras
    double wireDistance = 0; // mm, to the nearest border that changes the score
    bool removed = false; // it was there before and is gone now
};

// Finds the one dart that was added or removed between the pictures.
//
// Each camera shows the dart's axis as a line, and thereby a plane in space
// that contains the axis; the planes of two or more cameras intersect in
// the axis itself, which leads to the point where it meets the board. The
// tip needn't be visible for that. Returns nothing if the change doesn't
// look like exactly one dart in at least two cameras; the problem then says
// why, for the log.
std::optional<FoundDart> findDart(const std::vector<DartView> &views, std::string *problem = nullptr);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_DARTFINDER_H

#ifndef DARTOMAT_DETECTION_CALIBRATION_CAMERAMODEL_H
#define DARTOMAT_DETECTION_CALIBRATION_CAMERAMODEL_H

#include <array>

#include <opencv2/core/matx.hpp>
#include <opencv2/core/types.hpp>

#include "board/BoardGeometry.h"

namespace dartomat::detection {

// A straight line of sight in board coordinates (millimetres). z is the
// height above the board's surface, towards the player.
struct ViewRay
{
    cv::Vec3d origin; // the camera
    cv::Vec3d direction; // length 1
};

// The round borders between the fields, from the inner bull outwards.
inline constexpr std::array<double, 6> kNominalWireRadii {
    common::kInnerBullRadius,   common::kOuterBullRadius,   common::kTrebleInnerRadius,
    common::kTrebleOuterRadius, common::kDoubleInnerRadius, common::kDoubleOuterRadius
};

// The sizes in pixels that calibration and detection work with were
// measured in pictures of 1280x720. Other cameras see the board in more or
// fewer pixels: lengths grow with this factor, areas with its square.
double getPixelScale(const cv::Size &pictureSize);

// Where a camera is and how it sees the board: a pinhole camera with the
// usual lens distortion.
struct CameraModel
{
    cv::Size pictureSize;
    double focalLength = 0; // in pixels
    double distortion = 0; // of the undistorted distance from the middle, relative to the focal length
    // The finer points of a lens. Small, but at the edge of the board they
    // make up to three millimetres with a cheap one.
    cv::Point2d centerOffset; // pixels, of the lens' axis from the middle of the picture
    double outerDistortion = 0; // like distortion, but grows with the fourth power
    cv::Vec2d tangentialDistortion; // of a lens that isn't mounted quite straight
    // Camera coordinates = rotation * board coordinates + translation.
    cv::Matx33d rotation = cv::Matx33d::eye();
    cv::Vec3d translation;
    // Where the round wires really are (mm). The model is fitted to the
    // coloured rings, and the wires around them are about a millimetre
    // farther out or in; but the wires decide what a dart scores.
    std::array<double, 6> wireRadii = kNominalWireRadii;

    // Pixel centers have whole-numbered coordinates, as everywhere in OpenCV.
    cv::Point2d project(const cv::Vec3d &position) const;
    cv::Point2d project(const common::BoardPosition &position) const;

    cv::Vec3d getCameraPosition() const;
    ViewRay getViewRay(const cv::Point2d &pixel) const;
    // Where the line of sight meets the board's surface.
    common::BoardPosition toBoard(const cv::Point2d &pixel) const;

    // A place measured with this model in the measures of a standard
    // board, so that it is in the same field as between the real wires.
    common::BoardPosition toStandardBoard(const common::BoardPosition &position) const;

    // The same view of a board turned clockwise by this angle (degrees).
    CameraModel withBoardTurned(double angle) const;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_CAMERAMODEL_H

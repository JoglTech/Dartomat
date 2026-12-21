#include "calibration/CameraModel.h"

#include <cmath>
#include <numbers>

namespace dartomat::detection {

namespace {

constexpr int kUndistortSteps = 20;

cv::Point2d middleOf(const cv::Size &size)
{
    return { (size.width - 1) / 2.0, (size.height - 1) / 2.0 };
}

} // namespace

cv::Point2d CameraModel::project(const cv::Vec3d &position) const
{
    const cv::Vec3d seen = rotation * position + translation;
    const double x = seen[0] / seen[2];
    const double y = seen[1] / seen[2];
    const double scale = focalLength * (1.0 + distortion * (x * x + y * y));
    return middleOf(pictureSize) + cv::Point2d(x * scale, y * scale);
}

cv::Point2d CameraModel::project(const common::BoardPosition &position) const
{
    return project(cv::Vec3d(position.x, position.y, 0.0));
}

cv::Vec3d CameraModel::getCameraPosition() const
{
    return -(rotation.t() * translation);
}

ViewRay CameraModel::getViewRay(const cv::Point2d &pixel) const
{
    const cv::Point2d distorted = (pixel - middleOf(pictureSize)) / focalLength;
    cv::Point2d straight = distorted;
    for (int i = 0; i < kUndistortSteps; ++i) {
        straight = distorted / (1.0 + distortion * straight.dot(straight));
    }
    return { getCameraPosition(), cv::normalize(rotation.t() * cv::Vec3d(straight.x, straight.y, 1.0)) };
}

common::BoardPosition CameraModel::toBoard(const cv::Point2d &pixel) const
{
    const ViewRay ray = getViewRay(pixel);
    const double distance = -ray.origin[2] / ray.direction[2];
    return { ray.origin[0] + distance * ray.direction[0], ray.origin[1] + distance * ray.direction[1] };
}

CameraModel CameraModel::withBoardTurned(double angle) const
{
    const double radians = angle * std::numbers::pi / 180.0;
    const double c = std::cos(radians);
    const double s = std::sin(radians);
    CameraModel turned = *this;
    turned.rotation = rotation * cv::Matx33d(c, s, 0, -s, c, 0, 0, 0, 1);
    return turned;
}

} // namespace dartomat::detection

#include "calibration/CameraModel.h"

#include <cmath>
#include <numbers>

namespace dartomat::detection {

double getPixelScale(const cv::Size &pictureSize)
{
    constexpr double kReferenceArea = 1280.0 * 720.0;
    if (pictureSize.empty()) {
        return 1;
    }
    return std::sqrt(static_cast<double>(pictureSize.area()) / kReferenceArea);
}

namespace {

constexpr int kUndistortSteps = 20;

cv::Point2d centerOf(const CameraModel &model)
{
    return cv::Point2d((model.pictureSize.width - 1) / 2.0, (model.pictureSize.height - 1) / 2.0)
        + model.centerOffset;
}

double radialFactor(const CameraModel &model, const cv::Point2d &point)
{
    const double r2 = point.dot(point);
    return 1.0 + r2 * (model.distortion + r2 * model.outerDistortion);
}

cv::Point2d tangentialShift(const CameraModel &model, const cv::Point2d &point)
{
    const double r2 = point.dot(point);
    const double xy = 2 * point.x * point.y;
    const cv::Vec2d &t = model.tangentialDistortion;
    return { t[0] * xy + t[1] * (r2 + 2 * point.x * point.x), t[0] * (r2 + 2 * point.y * point.y) + t[1] * xy };
}

} // namespace

cv::Point2d CameraModel::project(const cv::Vec3d &position) const
{
    const cv::Vec3d seen = rotation * position + translation;
    const cv::Point2d straight(seen[0] / seen[2], seen[1] / seen[2]);
    return centerOf(*this)
        + focalLength * (straight * radialFactor(*this, straight) + tangentialShift(*this, straight));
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
    const cv::Point2d distorted = (pixel - centerOf(*this)) / focalLength;
    cv::Point2d straight = distorted;
    for (int i = 0; i < kUndistortSteps; ++i) {
        straight = (distorted - tangentialShift(*this, straight)) / radialFactor(*this, straight);
    }
    return { getCameraPosition(), cv::normalize(rotation.t() * cv::Vec3d(straight.x, straight.y, 1.0)) };
}

common::BoardPosition CameraModel::toBoard(const cv::Point2d &pixel) const
{
    const ViewRay ray = getViewRay(pixel);
    const double distance = -ray.origin[2] / ray.direction[2];
    return { ray.origin[0] + distance * ray.direction[0], ray.origin[1] + distance * ray.direction[1] };
}

common::BoardPosition CameraModel::toStandardBoard(const common::BoardPosition &position) const
{
    const double radius = std::hypot(position.x, position.y);
    if (radius <= 0) {
        return position;
    }
    // Stretched in between the wires, shifted beyond the outermost one.
    double standard = radius - wireRadii.back() + kNominalWireRadii.back();
    double lowerWire = 0;
    double lowerStandard = 0;
    for (std::size_t i = 0; i < wireRadii.size(); ++i) {
        if (radius < wireRadii[i]) {
            standard = lowerStandard
                + (radius - lowerWire) * (kNominalWireRadii[i] - lowerStandard) / (wireRadii[i] - lowerWire);
            break;
        }
        lowerWire = wireRadii[i];
        lowerStandard = kNominalWireRadii[i];
    }
    return { position.x * standard / radius, position.y * standard / radius };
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

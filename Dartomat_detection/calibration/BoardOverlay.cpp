#include "calibration/BoardOverlay.h"

#include <string>
#include <vector>

#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

constexpr int kShift = 4; // draws with 1/16 pixel precision
constexpr double kNumberRadius = 190; // between the double and the number ring

void drawLine(cv::Mat &picture, const CameraModel &model, const std::vector<common::BoardPosition> &positions)
{
    std::vector<cv::Point> points;
    for (const common::BoardPosition &position : positions) {
        const cv::Point2d pixel = model.project(position) * (1 << kShift);
        points.emplace_back(cvRound(pixel.x), cvRound(pixel.y));
    }
    cv::polylines(picture, points, false, { 255, 255, 0 }, 1, cv::LINE_AA, kShift);
}

} // namespace

cv::Mat drawBoardOverlay(const cv::Mat &picture, const CameraModel &model)
{
    cv::Mat result = picture.clone();
    for (const double radius : { common::kInnerBullRadius, common::kOuterBullRadius, common::kTrebleInnerRadius,
                                 common::kTrebleOuterRadius, common::kDoubleInnerRadius, common::kDoubleOuterRadius }) {
        std::vector<common::BoardPosition> circle;
        for (int angle = 0; angle <= 360; angle += 3) {
            circle.push_back(common::boardPositionAt(radius, angle));
        }
        drawLine(result, model, circle);
    }
    for (int i = 0; i < common::kSectorCount; ++i) {
        const double angle = i * common::kSectorAngle;
        std::vector<common::BoardPosition> wire;
        for (int k = 0; k <= 10; ++k) {
            const double radius =
                common::kOuterBullRadius + (common::kDoubleOuterRadius - common::kOuterBullRadius) * k / 10;
            wire.push_back(common::boardPositionAt(radius, angle + common::kSectorAngle / 2));
        }
        drawLine(result, model, wire);

        const std::string text = std::to_string(common::kSectorOrder[static_cast<std::size_t>(i)]);
        const cv::Size size = cv::getTextSize(text, cv::FONT_HERSHEY_SIMPLEX, 0.6, 2, nullptr);
        const cv::Point middle = model.project(common::boardPositionAt(kNumberRadius, angle));
        cv::putText(result, text, middle + cv::Point(-size.width / 2, size.height / 2), cv::FONT_HERSHEY_SIMPLEX, 0.6,
                    { 0, 255, 255 }, 2, cv::LINE_AA);
    }
    return result;
}

} // namespace dartomat::detection

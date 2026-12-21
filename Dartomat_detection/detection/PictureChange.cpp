#include "detection/PictureChange.h"

#include <algorithm>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

constexpr double kRegionRadius = 200; // mm, up to the numbers

// The brightness of the white beds, roughly.
int findWhiteLevel(const cv::Mat1b &gray, const cv::Mat1b &region)
{
    constexpr double kDarkerShare = 0.95;
    std::vector<int> histogram(256, 0);
    int total = 0;
    for (int y = 0; y < gray.rows; ++y) {
        for (int x = 0; x < gray.cols; ++x) {
            if (region(y, x) != 0) {
                ++histogram[gray(y, x)];
                ++total;
            }
        }
    }
    int count = 0;
    for (int level = 0; level < 256; ++level) {
        count += histogram[static_cast<std::size_t>(level)];
        if (count >= kDarkerShare * total) {
            return level;
        }
    }
    return 255;
}

} // namespace

cv::Mat1b findBoardRegion(const CameraModel &model, double height, int reduction)
{
    std::vector<cv::Point> points;
    for (int angle = 0; angle < 360; angle += 10) {
        const common::BoardPosition position = common::boardPositionAt(kRegionRadius, angle);
        for (const double z : { 0.0, height }) {
            const cv::Point2d pixel = model.project(cv::Vec3d(position.x, position.y, z)) / reduction;
            points.emplace_back(cvRound(pixel.x), cvRound(pixel.y));
        }
    }
    std::vector<cv::Point> hull;
    cv::convexHull(points, hull);
    cv::Mat1b region = cv::Mat1b::zeros(model.pictureSize.height / reduction, model.pictureSize.width / reduction);
    cv::fillConvexPoly(region, hull, 255);
    return region;
}

PictureChange comparePictures(const cv::Mat &before, const cv::Mat &after, const cv::Mat1b &region)
{
    // Relative to the brightness, so that dark pictures work as well.
    constexpr double kThresholdShare = 0.15;
    cv::Mat1b gray;
    cv::cvtColor(before, gray, cv::COLOR_BGR2GRAY);
    const int threshold = std::clamp(cvRound(kThresholdShare * findWhiteLevel(gray, region)), 8, 25);

    cv::Mat smoothBefore;
    cv::Mat smoothAfter;
    cv::GaussianBlur(before, smoothBefore, { 3, 3 }, 0);
    cv::GaussianBlur(after, smoothAfter, { 3, 3 }, 0);
    cv::Mat3b difference;
    cv::absdiff(smoothBefore, smoothAfter, difference);

    PictureChange change;
    change.mask.create(difference.size());
    std::transform(difference.begin(), difference.end(), region.begin(), change.mask.begin(),
                   [threshold](const cv::Vec3b &pixel, unsigned char inside) {
                       const bool changed = std::max({ pixel[0], pixel[1], pixel[2] }) > threshold;
                       return static_cast<unsigned char>(inside != 0 && changed ? 255 : 0);
                   });
    cv::morphologyEx(change.mask, change.mask, cv::MORPH_OPEN, cv::Mat::ones(3, 3, CV_8U));
    change.pixels = cv::countNonZero(change.mask);
    return change;
}

} // namespace dartomat::detection

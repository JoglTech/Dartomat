#include "detection/PictureChange.h"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

constexpr double kRegionRadius = 200; // mm, up to the numbers

// The level that this share of the values doesn't exceed.
int findPercentile(const std::vector<int> &histogram, double share)
{
    const int total = std::accumulate(histogram.begin(), histogram.end(), 0);
    int count = 0;
    for (std::size_t level = 0; level < histogram.size(); ++level) {
        count += histogram[level];
        if (count >= share * total) {
            return static_cast<int>(level);
        }
    }
    return static_cast<int>(histogram.size()) - 1;
}

cv::Mat1b toGray(const cv::Mat &picture)
{
    cv::Mat1b gray;
    cv::cvtColor(picture, gray, cv::COLOR_BGR2GRAY);
    return gray;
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

int findWhiteLevel(const cv::Mat &picture, const cv::Mat1b &region)
{
    constexpr double kDarkerShare = 0.95;
    const cv::Mat1b gray = toGray(picture);
    std::vector<int> histogram(256, 0);
    for (int y = 0; y < gray.rows; ++y) {
        for (int x = 0; x < gray.cols; ++x) {
            if (region(y, x) != 0) {
                ++histogram[gray(y, x)];
            }
        }
    }
    return findPercentile(histogram, kDarkerShare);
}

cv::Mat matchBrightness(const cv::Mat &picture, const cv::Mat &target, const cv::Mat1b &region)
{
    // The typical ratio between the two. Dark pixels say little about it,
    // and up to half of the board may show something else, like a hand.
    constexpr double kMinShareOfWhite = 0.3;
    constexpr int kStepsPerUnit = 200;
    constexpr double kMaxRatio = 8;
    constexpr double kNegligible = 0.05; // less is mostly rounding
    const double darkest = std::max(1.0, kMinShareOfWhite * findWhiteLevel(picture, region));
    const cv::Mat1b before = toGray(picture);
    const cv::Mat1b after = toGray(target);
    std::vector<int> histogram(static_cast<std::size_t>(kMaxRatio * kStepsPerUnit) + 1, 0);
    for (int y = 0; y < before.rows; y += 2) {
        for (int x = 0; x < before.cols; x += 2) {
            // A washed-out white doesn't tell how bright it really is.
            if (region(y, x) != 0 && before(y, x) >= darkest && before(y, x) < 250 && after(y, x) < 250) {
                const double ratio = std::min(kMaxRatio, static_cast<double>(after(y, x)) / before(y, x));
                ++histogram[static_cast<std::size_t>(std::lround(ratio * kStepsPerUnit))];
            }
        }
    }
    const double ratio = static_cast<double>(findPercentile(histogram, 0.5)) / kStepsPerUnit;
    if (std::abs(ratio - 1) <= kNegligible || ratio <= 0) {
        return picture;
    }
    cv::Mat matched;
    picture.convertTo(matched, -1, ratio);
    return matched;
}

int toReferenceArea(int pixels, const cv::Size &pictureSize)
{
    const double scale = getPixelScale(pictureSize);
    return cvRound(pixels / (scale * scale));
}

PictureChange comparePictures(const cv::Mat &before, const cv::Mat &after, const cv::Mat1b &region)
{
    // Relative to the brightness, so that dark pictures work as well.
    constexpr double kThresholdShare = 0.15;
    const int threshold = std::clamp(cvRound(kThresholdShare * findWhiteLevel(before, region)), 8, 25);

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

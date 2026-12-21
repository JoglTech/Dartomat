#include "calibration/NumberRing.h"

#include <algorithm>
#include <array>
#include <numbers>
#include <string>
#include <vector>

#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

// The part of the board where a number is looked for (mm). Generous: the
// ring stands off the board, so it seems displaced when seen at an angle.
constexpr int kInnerRadius = 186;
constexpr int kOuterRadius = 232;
constexpr int kStripWidth = 76;
constexpr double kNumberRadius = 206;

constexpr int kNumberWidth = 56;
constexpr int kNumberHeight = 26;
constexpr double kDigitHeight = 20;
constexpr double kWireThickness = 2.2;

// Straightens the ring around one sector; the outside is on top.
cv::Mat cutOutNumber(const cv::Mat1f &gray, const CameraModel &model, int sectorIndex)
{
    cv::Mat2f map(kOuterRadius - kInnerRadius, kStripWidth);
    for (int y = 0; y < map.rows; ++y) {
        for (int x = 0; x < map.cols; ++x) {
            const double radius = kOuterRadius - (y + 0.5);
            const double angle = sectorIndex * common::kSectorAngle
                + (x + 0.5 - kStripWidth / 2.0) / kNumberRadius * 180.0 / std::numbers::pi;
            const cv::Point2d pixel = model.project(common::boardPositionAt(radius, angle));
            map(y, x) = cv::Vec2f(static_cast<float>(pixel.x), static_cast<float>(pixel.y));
        }
    }
    cv::Mat1f strip;
    cv::remap(gray, strip, map, cv::noArray(), cv::INTER_LINEAR);
    // Keep only what is as thin as a wire: no logos, no lit surroundings.
    cv::morphologyEx(strip, strip, cv::MORPH_TOPHAT, cv::Mat::ones(9, 9, CV_8U));

    // Don't let single reflections dominate.
    std::vector<float> values(strip.begin(), strip.end());
    const auto limit = values.begin() + static_cast<std::ptrdiff_t>(values.size() * 97 / 100);
    std::nth_element(values.begin(), limit, values.end());
    return cv::min(strip, *limit + 1);
}

double similarity(const cv::Mat &strip, const cv::Mat &number)
{
    cv::Mat1f result;
    cv::matchTemplate(strip, number, result, cv::TM_CCOEFF_NORMED);
    double best = 0;
    cv::minMaxLoc(result, nullptr, &best);
    return best;
}

} // namespace

cv::Mat drawRingNumber(int number, bool upright)
{
    constexpr int kScale = 4; // drawn large, then reduced
    constexpr int kFont = cv::FONT_HERSHEY_SIMPLEX; // plain strokes, just like bent wire
    constexpr double kFontHeight = 21;
    const std::string text = std::to_string(number);
    const double fontScale = kDigitHeight * kScale / kFontHeight;
    int baseline = 0;
    const cv::Size size = cv::getTextSize(text, kFont, fontScale, 1, &baseline);

    cv::Mat1b large = cv::Mat1b::zeros(kNumberHeight * kScale, kNumberWidth * kScale);
    cv::putText(large, text, { (large.cols - size.width) / 2, (large.rows + size.height) / 2 }, kFont, fontScale, 255,
                cvRound(kWireThickness * kScale), cv::LINE_AA);
    if (!upright) {
        cv::rotate(large, large, cv::ROTATE_180);
    }
    cv::Mat1b small;
    cv::resize(large, small, { kNumberWidth, kNumberHeight }, 0, 0, cv::INTER_AREA);
    cv::GaussianBlur(small, small, {}, 1.2);
    // The wire that holds the numbers runs along their outer end.
    small.row(1) = cv::max(small.row(1), 150);
    small.row(2) = 255;
    small.row(3) = cv::max(small.row(3), 150);
    return small;
}

NumberRingReading readNumberRing(const cv::Mat &picture, const CameraModel &model)
{
    constexpr int kCount = common::kSectorCount;
    cv::Mat1f gray;
    cv::Mat gray8;
    cv::cvtColor(picture, gray8, cv::COLOR_BGR2GRAY);
    gray8.convertTo(gray, CV_32F);

    // How much does the number at each place look like each of the numbers?
    std::array<std::array<cv::Mat, 2>, kCount> numbers;
    for (int i = 0; i < kCount; ++i) {
        for (const bool upright : { false, true }) {
            cv::Mat1f number;
            drawRingNumber(common::kSectorOrder[static_cast<std::size_t>(i)], upright).convertTo(number, CV_32F);
            numbers[static_cast<std::size_t>(i)][upright] = number;
        }
    }
    cv::Mat1d looksLike(kCount, kCount);
    for (int place = 0; place < kCount; ++place) {
        const cv::Mat strip = cutOutNumber(gray, model, place);
        for (int i = 0; i < kCount; ++i) {
            const auto &views = numbers[static_cast<std::size_t>(i)];
            looksLike(place, i) = std::max(similarity(strip, views[0]), similarity(strip, views[1]));
        }
        // Some places are clearer than others, only the differences count ...
        looksLike.row(place) -= cv::mean(looksLike.row(place))[0];
    }
    for (int i = 0; i < kCount; ++i) {
        // ... and some numbers look a bit like everything.
        looksLike.col(i) -= cv::mean(looksLike.col(i))[0];
    }

    double best = -1;
    double second = -1;
    NumberRingReading reading;
    for (int steps = 0; steps < kCount; steps += 2) {
        double sum = 0;
        for (int i = 0; i < kCount; ++i) {
            sum += looksLike((i + steps) % kCount, i);
        }
        const double score = sum / kCount;
        if (score > best) {
            second = best;
            best = score;
            reading.steps = steps;
        } else {
            second = std::max(second, score);
        }
    }
    reading.certainty = best - second;
    return reading;
}

} // namespace dartomat::detection

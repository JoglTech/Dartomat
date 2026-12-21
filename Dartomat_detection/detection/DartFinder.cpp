#include "detection/DartFinder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

// A dart covers a few thousand pixels of the board, a hand many more.
constexpr int kMinDartPixels = 80;
constexpr int kMaxDartPixels = 14000;

constexpr double kAxisHeight = 60; // mm, about the middle of a dart
constexpr double kMaxSlope = 1.2; // about 50 degrees
constexpr double kMaxDisagreement = 2.0; // mm
constexpr double kMaxEntryRadius = 235; // mm, the whole board including its edge

// The dart as one camera sees it.
struct AxisLine
{
    std::size_t view = 0;
    cv::Point2d upperEnd; // at the flight
    cv::Point2d lowerEnd; // at the board
    double support = 0; // share of the change around the line that lies on it
};

constexpr double kHalfWidth = 5; // pixels, half of a barrel
constexpr double kMinLength = 30; // pixels
constexpr double kFlightHalfWidth = 45; // pixels

double distanceTo(const cv::Point2d &point, const cv::Point2d &origin, const cv::Point2d &direction)
{
    return std::abs((point - origin).cross(direction));
}

// Moves a line that roughly fits to the middle of the points it covers.
std::optional<AxisLine> centerLine(const std::vector<cv::Point> &points, cv::Point2d origin, cv::Point2d direction,
                                   double minSupport)
{
    std::vector<double> along;
    for (int i = 0; i < 5; ++i) {
        std::vector<cv::Point2d> close;
        cv::Point2d mean;
        for (const cv::Point &point : points) {
            if (distanceTo(point, origin, direction) < kHalfWidth) {
                close.emplace_back(point);
                mean += close.back();
            }
        }
        if (static_cast<int>(close.size()) < kMinDartPixels / 2) {
            return std::nullopt;
        }
        mean /= static_cast<double>(close.size());
        double xx = 0;
        double xy = 0;
        double yy = 0;
        for (const cv::Point2d &point : close) {
            const cv::Point2d offset = point - mean;
            xx += offset.x * offset.x;
            xy += offset.x * offset.y;
            yy += offset.y * offset.y;
        }
        const double angle = 0.5 * std::atan2(2 * xy, xx - yy);
        origin = mean;
        direction = { std::cos(angle), std::sin(angle) };
        if (direction.y < 0) {
            direction = -direction; // the cameras look up at the darts, so the board is below
        }
        along.clear();
        for (const cv::Point2d &point : close) {
            along.push_back((point - mean).dot(direction));
        }
    }

    // Leave out a few pixels at the ends, they may be noise.
    std::sort(along.begin(), along.end());
    const std::size_t left = along.size() / 100;
    AxisLine line;
    line.upperEnd = origin + direction * along[left];
    line.lowerEnd = origin + direction * along[along.size() - 1 - left];
    // Changes elsewhere, e.g. the light on the wall behind, don't count.
    const auto around = std::count_if(points.begin(), points.end(), [&](const cv::Point &point) {
        const double position = (cv::Point2d(point) - origin).dot(direction);
        return distanceTo(point, origin, direction) < kFlightHalfWidth && position > along.front() - kHalfWidth
            && position < along.back() + kHalfWidth;
    });
    line.support = static_cast<double>(along.size()) / static_cast<double>(around);
    if (cv::norm(line.lowerEnd - line.upperEnd) < kMinLength || line.support < minSupport) {
        return std::nullopt;
    }
    return line;
}

std::optional<AxisLine> findAxisLine(const cv::Mat1b &mask, cv::RNG &random)
{
    constexpr int kAttempts = 400;
    constexpr double kMinSupport = 0.2; // a flight seen from its broad side takes up a lot
    std::vector<cv::Point> points;
    cv::findNonZero(mask, points);
    if (static_cast<int>(points.size()) < kMinDartPixels) {
        return std::nullopt;
    }

    const auto pick = [&] {
        return cv::Point2d(points[static_cast<std::size_t>(random.uniform(0, static_cast<int>(points.size())))]);
    };

    cv::Point2d origin;
    cv::Point2d direction;
    int best = 0;
    for (int i = 0; i < kAttempts; ++i) {
        const cv::Point2d a = pick();
        const cv::Point2d d = pick() - a;
        const double length = cv::norm(d);
        if (length < kMinLength) {
            continue;
        }
        const auto count = static_cast<int>(std::count_if(points.begin(), points.end(), [&](const cv::Point &point) {
            return distanceTo(point, a, d / length) < kHalfWidth + 1;
        }));
        if (count > best) {
            best = count;
            origin = a;
            direction = d / length;
        }
    }
    if (best == 0) {
        return std::nullopt;
    }

    return centerLine(points, origin, direction, kMinSupport);
}

struct Axis
{
    common::BoardPosition position;
    cv::Vec2d slope;
    double disagreement = 0; // mm

    cv::Vec3d at(double height) const
    {
        return { position.x + slope[0] * height, position.y + slope[1] * height, height };
    }
};

// Intersects the planes in which the cameras see the axis (least squares).
std::optional<Axis> intersect(const std::vector<DartView> &views, const std::vector<AxisLine> &lines)
{
    cv::Matx44d products;
    cv::Vec4d sums;
    std::vector<std::pair<cv::Vec4d, double>> equations;
    for (const AxisLine &line : lines) {
        const CameraModel &model = views[line.view].model;
        const ViewRay upper = model.getViewRay(line.upperEnd);
        const ViewRay lower = model.getViewRay(line.lowerEnd);
        const cv::Vec3d normal = cv::normalize(upper.direction.cross(lower.direction));
        const double offset = normal.dot(upper.origin);
        for (const double height : { 0.0, kAxisHeight }) {
            const cv::Vec4d row(normal[0], normal[1], normal[0] * height, normal[1] * height);
            const double value = offset - normal[2] * height;
            products += row * row.t();
            sums += row * value;
            equations.emplace_back(row, value);
        }
    }
    cv::Vec4d solution;
    if (!cv::solve(products, sums, solution, cv::DECOMP_CHOLESKY)) {
        return std::nullopt;
    }
    Axis axis;
    axis.position = { solution[0], solution[1] };
    axis.slope = { solution[2], solution[3] };
    for (const auto &[row, value] : equations) {
        axis.disagreement = std::max(axis.disagreement, std::abs(row.dot(solution) - value));
    }
    return axis;
}

// Two planes always intersect somewhere. A real dart also has its lower end
// near the board and its upper end well above it, in every camera's view.
bool isPlausible(const Axis &axis, const std::vector<DartView> &views, const std::vector<AxisLine> &lines)
{
    constexpr double kLowestStart = -12; // mm
    constexpr double kHighestStart = 45; // the tip may be invisible on a black bed
    constexpr double kLowestEnd = 45;
    constexpr double kHighestEnd = 220;
    if (axis.disagreement > kMaxDisagreement || cv::norm(axis.slope) > kMaxSlope
        || std::hypot(axis.position.x, axis.position.y) > kMaxEntryRadius) {
        return false;
    }
    return std::all_of(lines.begin(), lines.end(), [&](const AxisLine &line) {
        const CameraModel &model = views[line.view].model;
        // The height whose place on the axis is seen closest to the pixel.
        const auto heightOf = [&](const cv::Point2d &pixel) {
            const ViewRay ray = model.getViewRay(pixel);
            const cv::Vec3d along(axis.slope[0], axis.slope[1], 1);
            const cv::Vec3d start = axis.at(0) - ray.origin;
            const double b = along.dot(ray.direction);
            return (b * ray.direction.dot(start) - along.dot(start)) / (along.dot(along) - b * b);
        };
        const double lower = heightOf(line.lowerEnd);
        const double upper = heightOf(line.upperEnd);
        return lower > kLowestStart && lower < kHighestStart && upper > kLowestEnd && upper < kHighestEnd;
    });
}

// Measures the lines again without the flight, which needn't look
// symmetrical and may be bent.
std::vector<AxisLine> withoutFlight(const Axis &axis, const std::vector<DartView> &views,
                                    const std::vector<AxisLine> &lines)
{
    constexpr double kFlightHeight = 85; // mm
    std::vector<AxisLine> result;
    for (const AxisLine &line : lines) {
        const DartView &view = views[line.view];
        const cv::Point2d bottom = view.model.project(axis.at(-5));
        const cv::Point2d top = view.model.project(axis.at(kFlightHeight));
        const double length = cv::norm(bottom - top);
        const cv::Point2d direction = (bottom - top) / length;
        std::vector<cv::Point> points;
        cv::findNonZero(view.change.mask, points);
        std::erase_if(points, [&](const cv::Point &point) {
            const double along = (cv::Point2d(point) - top).dot(direction);
            return along < 0 || along > length;
        });
        const auto better = centerLine(points, top, direction, 0);
        result.push_back(better.value_or(line));
        result.back().view = line.view;
        result.back().support = line.support;
    }
    return result;
}

double findWireDistance(const common::BoardPosition &position)
{
    const double radius = std::hypot(position.x, position.y);
    double distance = 1000;
    for (const double border : { common::kInnerBullRadius, common::kOuterBullRadius, common::kTrebleInnerRadius,
                                 common::kTrebleOuterRadius, common::kDoubleInnerRadius, common::kDoubleOuterRadius }) {
        distance = std::min(distance, std::abs(radius - border));
    }
    if (radius > common::kOuterBullRadius && radius < common::kDoubleOuterRadius) {
        const double angle = std::atan2(position.x, position.y) * 180.0 / std::numbers::pi;
        const double beyond = std::fmod(angle + 360 + common::kSectorAngle / 2, common::kSectorAngle);
        const double degrees = std::min(beyond, common::kSectorAngle - beyond);
        distance = std::min(distance, radius * std::sin(degrees * std::numbers::pi / 180.0));
    }
    return distance;
}

// The empty board's black and white beds are known, so the picture that
// deviates more from them where something changed is the one with the dart.
bool wasThereBefore(const std::vector<DartView> &views, const std::vector<AxisLine> &lines)
{
    constexpr double kWireMargin = 3; // mm
    double excess = 0;
    for (const AxisLine &line : lines) {
        const DartView &view = views[line.view];
        cv::Mat1b before;
        cv::Mat1b after;
        cv::cvtColor(view.before, before, cv::COLOR_BGR2GRAY);
        cv::cvtColor(view.after, after, cv::COLOR_BGR2GRAY);

        // 0: white bed, 1: black bed
        std::array<double, 2> sums {};
        std::array<double, 2> counts {};
        std::vector<std::pair<cv::Point, std::size_t>> changed;
        for (int y = 0; y < before.rows; y += 2) {
            for (int x = 0; x < before.cols; x += 2) {
                const common::BoardPosition position = view.model.toBoard(cv::Point2d(x, y));
                const common::BoardField field = common::fieldAt(position);
                if (field.ring != common::Ring::Single || findWireDistance(position) < kWireMargin) {
                    continue;
                }
                const auto index = std::find(common::kSectorOrder.begin(), common::kSectorOrder.end(), field.sector)
                    - common::kSectorOrder.begin();
                const std::size_t bed = index % 2 == 0 ? 1 : 0;
                if (view.change.mask(y, x) != 0) {
                    changed.emplace_back(cv::Point(x, y), bed);
                } else {
                    sums[bed] += before(y, x);
                    counts[bed] += 1;
                }
            }
        }
        if (counts[0] == 0 || counts[1] == 0) {
            continue;
        }
        for (const auto &[pixel, bed] : changed) {
            const double expected = sums[bed] / counts[bed];
            excess += std::abs(before(pixel) - expected) - std::abs(after(pixel) - expected);
        }
    }
    return excess > 0;
}

} // namespace

std::optional<FoundDart> findDart(const std::vector<DartView> &views, std::string *problem)
{
    const auto fail = [problem](const std::string &text) {
        if (problem) {
            *problem = text;
        }
        return std::nullopt;
    };
    cv::RNG random(1); // the same pictures always give the same result
    std::vector<AxisLine> lines;
    for (std::size_t i = 0; i < views.size(); ++i) {
        const cv::Mat1b onBoard = views[i].change.mask & findBoardRegion(views[i].model, 0);
        if (cv::countNonZero(onBoard) > kMaxDartPixels) {
            return fail("too large for a dart in camera " + std::to_string(views[i].camera + 1));
        }
        if (auto line = findAxisLine(views[i].change.mask, random)) {
            line->view = i;
            lines.push_back(*line);
        }
    }
    if (lines.size() < 2) {
        return fail("looks like a dart in " + std::to_string(lines.size()) + " camera(s) only");
    }

    // All cameras together, or else the best pair: another dart may hide
    // this one from the remaining camera.
    std::optional<Axis> axis = intersect(views, lines);
    const std::string disagreement = axis ? std::to_string(axis->disagreement) + " mm" : "unknown";
    if (axis && !isPlausible(*axis, views, lines)) {
        axis.reset();
    }
    if (!axis && lines.size() > 2) {
        double bestSupport = 0;
        std::vector<AxisLine> bestLines;
        for (std::size_t a = 0; a < lines.size(); ++a) {
            for (std::size_t b = a + 1; b < lines.size(); ++b) {
                const std::vector<AxisLine> pair { lines[a], lines[b] };
                const double support = std::min(pair[0].support, pair[1].support);
                const auto candidate = intersect(views, pair);
                if (candidate && support > bestSupport && isPlausible(*candidate, views, pair)) {
                    bestSupport = support;
                    axis = candidate;
                    bestLines = pair;
                }
            }
        }
        lines = bestLines;
    }
    if (!axis) {
        return fail("the views of " + std::to_string(views.size()) + " cameras don't make up one dart (off by "
                    + disagreement + ")");
    }

    const std::vector<AxisLine> refinedLines = withoutFlight(*axis, views, lines);
    if (const auto refined = intersect(views, refinedLines);
        refined && refined->disagreement < axis->disagreement + 0.5 && isPlausible(*refined, views, lines)) {
        axis = refined;
    }

    FoundDart dart;
    dart.position = axis->position;
    dart.slope = axis->slope;
    dart.cameras = static_cast<int>(lines.size());
    dart.disagreement = axis->disagreement;
    dart.wireDistance = findWireDistance(axis->position);
    dart.removed = wasThereBefore(views, lines);
    return dart;
}

} // namespace dartomat::detection

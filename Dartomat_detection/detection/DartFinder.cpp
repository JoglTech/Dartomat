#include "detection/DartFinder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

#include <opencv2/core.hpp>
#include <opencv2/core/utility.hpp>
#include <opencv2/imgproc.hpp>

namespace dartomat::detection {

namespace {

// All sizes in pixels here are those of a 1280x720 picture; for other
// cameras they are scaled by getPixelScale(), areas with its square.

// A dart covers a few thousand pixels of the board, a hand many more.
constexpr int kMinDartPixels = 80;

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

int scaleArea(double pixels, double scale)
{
    return std::max(1, cvRound(pixels * scale * scale));
}

double distanceTo(const cv::Point2d &point, const cv::Point2d &origin, const cv::Point2d &direction)
{
    return std::abs((point - origin).cross(direction));
}

// Moves a line that roughly fits to the middle of the points it covers.
std::optional<AxisLine> centerLine(const std::vector<cv::Point> &points, cv::Point2d origin, cv::Point2d direction,
                                   double minSupport, double scale)
{
    const double halfWidth = kHalfWidth * scale;
    std::vector<double> along;
    for (int i = 0; i < 5; ++i) {
        std::vector<cv::Point2d> close;
        cv::Point2d mean;
        for (const cv::Point &point : points) {
            if (distanceTo(point, origin, direction) < halfWidth) {
                close.emplace_back(point);
                mean += close.back();
            }
        }
        if (static_cast<int>(close.size()) < scaleArea(kMinDartPixels / 2, scale)) {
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
        return distanceTo(point, origin, direction) < kFlightHalfWidth * scale && position > along.front() - halfWidth
            && position < along.back() + halfWidth;
    });
    line.support = static_cast<double>(along.size()) / static_cast<double>(around);
    if (cv::norm(line.lowerEnd - line.upperEnd) < kMinLength * scale || line.support < minSupport) {
        return std::nullopt;
    }
    return line;
}

// The lines that may be the dart, the most likely one first. Usually that is
// the right one, but it may also be the edge of a flight.
std::vector<AxisLine> findAxisLines(const cv::Mat1b &mask, cv::RNG &random, double scale)
{
    constexpr std::size_t kMaxLines = 4;
    constexpr double kSameDirection = 0.12; // sine of the angle between two lines, about 7 degrees
    constexpr double kSameDistance = 12; // pixels
    constexpr int kAttempts = 400;
    constexpr double kMinSupport = 0.2; // a flight seen from its broad side takes up a lot
    std::vector<cv::Point> points;
    cv::findNonZero(mask, points);
    if (static_cast<int>(points.size()) < scaleArea(kMinDartPixels, scale)) {
        return {};
    }

    const auto pick = [&] {
        return cv::Point2d(points[static_cast<std::size_t>(random.uniform(0, static_cast<int>(points.size())))]);
    };

    struct Candidate
    {
        cv::Point2d origin;
        cv::Point2d direction;
        std::ptrdiff_t count;
    };
    std::vector<Candidate> candidates;
    for (int i = 0; i < kAttempts; ++i) {
        const cv::Point2d a = pick();
        const cv::Point2d d = pick() - a;
        const double length = cv::norm(d);
        if (length < kMinLength * scale) {
            continue;
        }
        const auto count = std::count_if(points.begin(), points.end(), [&](const cv::Point &point) {
            return distanceTo(point, a, d / length) < (kHalfWidth + 1) * scale;
        });
        candidates.push_back({ a, d / length, count });
    }
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate &a, const Candidate &b) { return a.count > b.count; });

    std::vector<Candidate> different;
    std::vector<AxisLine> lines;
    for (const Candidate &candidate : candidates) {
        const bool known = std::any_of(different.begin(), different.end(), [&](const Candidate &other) {
            return std::abs(candidate.direction.cross(other.direction)) < kSameDirection
                && distanceTo(candidate.origin, other.origin, other.direction) < kSameDistance * scale;
        });
        if (known) {
            continue;
        }
        different.push_back(candidate);
        if (const auto line = centerLine(points, candidate.origin, candidate.direction, kMinSupport, scale)) {
            lines.push_back(*line);
        }
        if (different.size() == kMaxLines) {
            break;
        }
    }
    return lines;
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
    // The lower part may be invisible on a black bed. That's no problem if
    // three cameras confirm the axis.
    const double highestStart = lines.size() > 2 ? 70 : 45;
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
        return lower > kLowestStart && lower < highestStart && upper > kLowestEnd && upper < kHighestEnd;
    });
}

// The combination of one line per camera that makes up a dart best.
std::optional<std::vector<AxisLine>> findConfirmedLines(const std::vector<DartView> &views,
                                                        const std::vector<std::vector<AxisLine>> &allLines)
{
    std::optional<std::vector<AxisLine>> best;
    double bestSupport = 0;
    std::vector<std::size_t> chosen(allLines.size(), 0);
    for (;;) {
        std::vector<AxisLine> lines;
        double support = 0;
        for (std::size_t i = 0; i < allLines.size(); ++i) {
            lines.push_back(allLines[i][chosen[i]]);
            support += lines.back().support;
        }
        if (support > bestSupport) {
            const auto axis = intersect(views, lines);
            if (axis && isPlausible(*axis, views, lines)) {
                best = lines;
                bestSupport = support;
            }
        }
        // Counts through all combinations.
        std::size_t digit = 0;
        while (digit < chosen.size() && ++chosen[digit] == allLines[digit].size()) {
            chosen[digit++] = 0;
        }
        if (digit == chosen.size()) {
            return best;
        }
    }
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
        const auto better = centerLine(points, top, direction, 0, getPixelScale(view.model.pictureSize));
        result.push_back(better.value_or(line));
        result.back().view = line.view;
        result.back().support = line.support;
    }
    return result;
}

// Whether two cameras also see a change of a dart's size elsewhere.
bool isMoreThanOneDart(const Axis &axis, const std::vector<DartView> &views)
{
    constexpr double kDartLength = 170; // mm
    constexpr int kMinOtherPixels = 800;
    int cameras = 0;
    for (const DartView &view : views) {
        const double scale = getPixelScale(view.model.pictureSize);
        cv::Mat1b others = view.change.mask & findBoardRegion(view.model, 0);
        cv::line(others, view.model.project(axis.at(-5)), view.model.project(axis.at(kDartLength)), 0,
                 std::max(1, cvRound(2 * kFlightHalfWidth * scale)));
        cameras += cv::countNonZero(others) > scaleArea(kMinOtherPixels, scale) ? 1 : 0;
    }
    return cameras >= 2;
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

} // namespace

cv::Mat1b findBedMap(const CameraModel &model)
{
    constexpr double kWireMargin = 3; // mm
    cv::Mat1b beds(model.pictureSize.height / 2, model.pictureSize.width / 2);
    cv::parallel_for_(cv::Range(0, beds.rows), [&](const cv::Range &rows) {
        for (int row = rows.start; row < rows.end; ++row) {
            for (int column = 0; column < beds.cols; ++column) {
                const common::BoardPosition position = model.toBoard(cv::Point2d(2 * column, 2 * row));
                const common::BoardField field = common::fieldAt(position);
                std::uint8_t bed = 0;
                if (field.ring == common::Ring::Single && findWireDistance(position) >= kWireMargin) {
                    const auto index = std::find(common::kSectorOrder.begin(), common::kSectorOrder.end(),
                                                 field.sector)
                        - common::kSectorOrder.begin();
                    bed = index % 2 == 0 ? 2 : 1;
                }
                beds(row, column) = bed;
            }
        }
    });
    return beds;
}

double findRemovedShare(const std::vector<DartView> &views)
{
    // Gray levels summed up over the pixels; a dart makes some thousands. Less
    // is noise, and then a dart that arrived is the likelier story.
    constexpr double kMinEvidence = 100;
    double removed = 0;
    double added = 0;
    for (const DartView &view : views) {
        cv::Mat1b before;
        cv::Mat1b after;
        cv::cvtColor(view.before, before, cv::COLOR_BGR2GRAY);
        cv::cvtColor(view.after, after, cv::COLOR_BGR2GRAY);
        const cv::Mat1b beds = view.beds.empty() ? findBedMap(view.model) : view.beds;

        // 0: white bed, 1: black bed
        std::array<double, 2> sums {};
        std::array<double, 2> counts {};
        std::vector<std::pair<cv::Point, std::size_t>> changed;
        for (int y = 0; y < before.rows && y / 2 < beds.rows; y += 2) {
            for (int x = 0; x < before.cols && x / 2 < beds.cols; x += 2) {
                const int kind = beds(y / 2, x / 2);
                if (kind == 0) {
                    continue;
                }
                const std::size_t bed = kind == 2 ? 1 : 0;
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
        // As at 1280x720, so that each camera weighs the same.
        const double scale = getPixelScale(view.model.pictureSize);
        for (const auto &[pixel, bed] : changed) {
            const double expected = sums[bed] / counts[bed];
            const double cleared = std::abs(before(pixel) - expected) - std::abs(after(pixel) - expected);
            (cleared > 0 ? removed : added) += std::abs(cleared) / (scale * scale);
        }
    }
    return removed + added > kMinEvidence ? removed / (removed + added) : 0;
}

namespace {

// The share of the change that lies on darts which were there before: the
// new dart covers them or is covered by them, or nudged them.
double findOverlap(const DartView &view)
{
    constexpr int kMargin = 3; // pixels
    const int changed = cv::countNonZero(view.change.mask);
    if (view.otherDarts.empty() || changed == 0) {
        return 0;
    }
    cv::Mat1b near;
    cv::dilate(view.otherDarts, near, cv::Mat(), cv::Point(-1, -1),
               std::max(1, cvRound(kMargin * getPixelScale(view.model.pictureSize))));
    return static_cast<double>(cv::countNonZero(view.change.mask & near)) / changed;
}

std::optional<FoundDart> findDartIn(const std::vector<DartView> &views, std::string *problem);

} // namespace

bool isDartSized(const std::vector<DartView> &views)
{
    int large = 0;
    for (const DartView &view : views) {
        const cv::Size size = view.model.pictureSize;
        const int onBoard = toReferenceArea(cv::countNonZero(view.change.mask & findBoardRegion(view.model, 0)), size);
        if (onBoard > kMaxNearDartPixels) {
            return false;
        }
        if (onBoard > kMaxDartPixels || toReferenceArea(view.change.pixels, size) > 2 * kMaxDartPixels) {
            ++large;
        }
    }
    return large <= 1;
}

std::optional<FoundDart> findDart(const std::vector<DartView> &views, std::string *problem)
{
    // A dart right next to one camera looks too large there; the other two
    // see it fine.
    if (views.size() == 3) {
        std::vector<int> onBoard;
        for (const DartView &view : views) {
            onBoard.push_back(toReferenceArea(cv::countNonZero(view.change.mask & findBoardRegion(view.model, 0)),
                                              view.model.pictureSize));
        }
        const auto largest = std::max_element(onBoard.begin(), onBoard.end()) - onBoard.begin();
        if (onBoard[static_cast<std::size_t>(largest)] > kMaxDartPixels && isDartSized(views)) {
            std::vector<DartView> others = views;
            others.erase(others.begin() + largest);
            return findDartIn(others, problem);
        }
    }

    // Measured with darts placed right next to each other: above this, the
    // camera rather spoils the result.
    constexpr double kMaxOverlap = 0.6;
    if (views.size() == 3) {
        std::vector<double> overlaps;
        for (const DartView &view : views) {
            overlaps.push_back(findOverlap(view));
        }
        const auto worst = std::max_element(overlaps.begin(), overlaps.end()) - overlaps.begin();
        if (overlaps[static_cast<std::size_t>(worst)] > kMaxOverlap) {
            std::vector<DartView> others = views;
            others.erase(others.begin() + worst);
            if (auto dart = findDartIn(others, nullptr)) {
                return dart;
            }
        }
    }
    return findDartIn(views, problem);
}

namespace {

std::optional<FoundDart> findDartIn(const std::vector<DartView> &views, std::string *problem)
{
    const auto fail = [problem](const std::string &text) {
        if (problem) {
            *problem = text;
        }
        return std::nullopt;
    };
    cv::RNG random(1); // the same pictures always give the same result
    std::vector<AxisLine> lines; // the most likely one per camera
    std::vector<std::vector<AxisLine>> allLines;
    for (std::size_t i = 0; i < views.size(); ++i) {
        const cv::Mat1b onBoard = views[i].change.mask & findBoardRegion(views[i].model, 0);
        if (toReferenceArea(cv::countNonZero(onBoard), views[i].model.pictureSize) > kMaxDartPixels) {
            return fail("too large for a dart in camera " + std::to_string(views[i].camera + 1));
        }
        std::vector<AxisLine> found
            = findAxisLines(views[i].change.mask, random, getPixelScale(views[i].model.pictureSize));
        for (AxisLine &line : found) {
            line.view = i;
        }
        if (!found.empty()) {
            lines.push_back(found.front());
            allLines.push_back(std::move(found));
        }
    }
    if (lines.size() < 2) {
        return fail("looks like a dart in " + std::to_string(lines.size()) + " camera(s) only");
    }

    // All cameras together, or else the best pair: another dart may hide
    // this one from the remaining camera. Less likely lines only count if
    // three cameras confirm each other; two planes always intersect.
    std::optional<Axis> axis = intersect(views, lines);
    const std::string disagreement = axis ? std::to_string(axis->disagreement) + " mm" : "unknown";
    if (axis && !isPlausible(*axis, views, lines)) {
        axis.reset();
    }
    if (!axis && lines.size() > 2) {
        if (const auto confirmed = findConfirmedLines(views, allLines)) {
            lines = *confirmed;
            axis = intersect(views, lines);
        }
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

    // Each camera has measured the wires on its own.
    common::BoardPosition standard;
    for (const AxisLine &line : lines) {
        const common::BoardPosition seen = views[line.view].model.toStandardBoard(axis->position);
        standard.x += seen.x / static_cast<double>(lines.size());
        standard.y += seen.y / static_cast<double>(lines.size());
    }

    FoundDart dart;
    dart.position = standard;
    dart.slope = axis->slope;
    dart.cameras = static_cast<int>(lines.size());
    dart.disagreement = axis->disagreement;
    dart.wireDistance = findWireDistance(standard);
    std::vector<DartView> clearViews;
    for (const AxisLine &line : lines) {
        clearViews.push_back(views[line.view]);
    }
    dart.removed = findRemovedShare(clearViews) > 0.5;
    // Darts arrive one by one, but may be pulled out together.
    if (dart.removed && isMoreThanOneDart(*axis, views)) {
        return fail("more than one dart is gone");
    }
    return dart;
}

} // namespace

} // namespace dartomat::detection

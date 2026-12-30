#include "calibration/BoardCalibrator.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <numbers>
#include <vector>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include "calibration/ModelFitter.h"
#include "calibration/NumberRing.h"
#include "calibration/RoughBoardFinder.h"
#include "detection/PictureChange.h"

namespace dartomat::detection {

namespace {

// Below these the result isn't trusted. Good pictures reach a share of
// 0.7-0.8, an error of 0.5 pixels and a certainty of 0.04-0.06.
constexpr double kMinVisibleShare = 0.35;
constexpr double kMinRingShare = 0.2; // the wires alone match boards of any size
// The model is only reliable where edges were found, so they must come from
// all around the board and not just e.g. from one half of it.
constexpr int kMinVisibleSectors = 16;
constexpr std::size_t kMinEdgesPerSector = 8; // of 42
constexpr double kMaxErrorPixels = 1.5; // of 1280x720, like all pixels here
constexpr double kMinNumberCertainty = 0.015;

constexpr double kGoodEdgeError = 2; // pixels

struct EdgeImages
{
    cv::Mat1f gray; // separates black and white beds
    cv::Mat1f color; // separates red and green from both
};

struct FoundEdge
{
    Observation observation;
    int sector = 0;
    double pixelsPerMillimetre = 0;
};

struct EdgeSearch
{
    std::vector<FoundEdge> found;
    std::size_t expected = 0;
    std::size_t expectedRings = 0; // part of the above

    std::vector<Observation> getObservations() const
    {
        std::vector<Observation> observations;
        observations.reserve(found.size());
        for (const FoundEdge &edge : found) {
            observations.push_back(edge.observation);
        }
        return observations;
    }
};

float sample(const cv::Mat1f &image, const cv::Point2d &point)
{
    if (!(point.x >= 0 && point.y >= 0 && point.x < image.cols - 1 && point.y < image.rows - 1)) {
        return 0;
    }
    const int x = static_cast<int>(point.x);
    const int y = static_cast<int>(point.y);
    const auto fx = static_cast<float>(point.x - x);
    const auto fy = static_cast<float>(point.y - y);
    return (image(y, x) * (1 - fx) + image(y, x + 1) * fx) * (1 - fy)
        + (image(y + 1, x) * (1 - fx) + image(y + 1, x + 1) * fx) * fy;
}

// Looks for the strongest step from dark to bright near where the model
// expects the edge, crossing it in the given direction (on the board).
std::optional<FoundEdge> findEdge(const cv::Mat1f &image, const CameraModel &model, const common::BoardPosition &board,
                                  const cv::Point2d &darkToBright, double reach, double minStep)
{
    constexpr double kSpacing = 0.25; // pixels
    constexpr int kSide = 6; // samples averaged on either side

    const cv::Point2d expected = model.project(board);
    const cv::Point2d across =
        model.project(common::BoardPosition { board.x + darkToBright.x, board.y + darkToBright.y }) - expected;
    const double scale = cv::norm(across);
    if (!(scale > 0)) {
        return std::nullopt;
    }
    const cv::Point2d direction = across / scale;

    const int half = static_cast<int>(reach / kSpacing) + kSide + 1;
    std::vector<float> values;
    for (int i = -half; i <= half; ++i) {
        values.push_back(sample(image, expected + direction * (i * kSpacing)));
    }
    std::vector<double> steps(values.size(), 0.0);
    for (std::size_t i = kSide; i + kSide < values.size(); ++i) {
        double sum = 0;
        for (std::size_t k = 1; k <= kSide; ++k) {
            sum += values[i + k] - values[i - k];
        }
        steps[i] = sum / kSide;
    }
    const auto strongest = std::max_element(steps.begin(), steps.end());
    const auto index = strongest - steps.begin();
    if (*strongest < minStep || index <= kSide || index + kSide + 1 >= static_cast<std::ptrdiff_t>(steps.size())) {
        return std::nullopt; // no edge, or it lies outside
    }
    const double before = *(strongest - 1);
    const double after = *(strongest + 1);
    const double curve = before - 2 * *strongest + after;
    const double fraction = curve < 0 ? 0.5 * (before - after) / curve : 0;
    const double distance = (static_cast<double>(index - half) + fraction) * kSpacing;
    return FoundEdge { { board, expected + direction * distance, direction, EdgeKind::None, {} }, 0, scale };
}

EdgeSearch findEdges(const EdgeImages &images, const CameraModel &model, double reach)
{
    constexpr double kMinColorStep = 12;
    constexpr double kMinGrayStep = 28;
    EdgeSearch search;
    const auto look = [&](int sector, const cv::Mat1f &image, const common::BoardPosition &board,
                          const cv::Point2d &darkToBright, double minStep, EdgeKind kind, const cv::Point2d &shift) {
        ++search.expected;
        search.expectedRings += kind == EdgeKind::Ring;
        if (auto edge = findEdge(image, model, board, darkToBright, reach, minStep)) {
            edge->sector = sector;
            edge->observation.kind = kind;
            edge->observation.shift = shift;
            search.found.push_back(*edge);
        }
    };

    // Where the coloured rings begin and end, away from the wires.
    struct RingEdge
    {
        double radius;
        bool outer;
    };
    for (const RingEdge ring : { RingEdge { common::kOuterBullRadius, true },
                                 RingEdge { common::kTrebleInnerRadius, false },
                                 RingEdge { common::kTrebleOuterRadius, true },
                                 RingEdge { common::kDoubleInnerRadius, false },
                                 RingEdge { common::kDoubleOuterRadius, true } }) {
        const bool bull = ring.radius == common::kOuterBullRadius;
        for (int sector = 0; sector < common::kSectorCount; ++sector) {
            for (const double offset : { -6.0, -3.0, 0.0, 3.0, 6.0 }) {
                if (bull && offset != 0.0) {
                    continue;
                }
                const double angle = sector * common::kSectorAngle + offset;
                const common::BoardPosition outward = common::boardPositionAt(1, angle);
                const cv::Point2d away = cv::Point2d(outward.x, outward.y) * (ring.outer ? 1.0 : -1.0);
                look(sector, images.color, common::boardPositionAt(ring.radius, angle), -away, kMinColorStep,
                     EdgeKind::Ring, away);
            }
        }
    }

    // The wires between the sectors, in the single beds.
    for (int sector = 0; sector < common::kSectorCount; ++sector) {
        const double angle = (sector + 0.5) * common::kSectorAngle;
        const common::BoardPosition clockwise = common::boardPositionAt(1, angle + 90);
        // The 20 is black, and so is every other sector from there.
        const cv::Point2d toWhite = cv::Point2d(clockwise.x, clockwise.y) * (sector % 2 == 0 ? 1.0 : -1.0);
        const auto lookAlong = [&](double from, double to, double spacing) {
            for (double radius = from; radius < to; radius += spacing) {
                look(sector, images.gray, common::boardPositionAt(radius, angle), toWhite, kMinGrayStep,
                     EdgeKind::Wire, -toWhite);
            }
        };
        lookAlong(30, 95, 6);
        lookAlong(112, 158, 5);
    }
    return search;
}

// Turns the model so that its 20 lies on a black sector.
CameraModel alignSectors(const cv::Mat1f &gray, const CameraModel &model)
{
    std::complex<double> sum;
    const auto addCircle = [&](double radius) {
        for (int i = 0; i < 720; ++i) {
            const double angle = i / 2.0;
            // Black and white repeat ten times around the board.
            sum += static_cast<double>(sample(gray, model.project(common::boardPositionAt(radius, angle))))
                * std::polar(1.0, 10 * angle * std::numbers::pi / 180.0);
        }
    };
    for (double radius = 40; radius < 95; radius += 5) {
        addCircle(radius);
    }
    for (double radius = 112; radius < 158; radius += 4) {
        addCircle(radius);
    }
    const double whiteSector = std::arg(sum) * 180.0 / std::numbers::pi / 10;
    return model.withBoardTurned(whiteSector - common::kSectorAngle);
}

double medianOf(std::vector<double> values)
{
    if (values.empty()) {
        return 0;
    }
    const auto middle = values.begin() + static_cast<std::ptrdiff_t>(values.size() / 2);
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}

struct EdgeCount
{
    std::size_t rings = 0;
    std::size_t wires = 0;
    std::array<std::size_t, common::kSectorCount> perSector {};

    int getVisibleSectors() const
    {
        return static_cast<int>(std::count_if(perSector.begin(), perSector.end(),
                                              [](std::size_t edges) { return edges >= kMinEdgesPerSector; }));
    }
};

EdgeCount countGoodEdges(const EdgeSearch &search, const FittedModel &model)
{
    EdgeCount count;
    for (const FoundEdge &edge : search.found) {
        if (std::abs(model.getError(edge.observation)) < kGoodEdgeError * getPixelScale(model.camera.pictureSize)) {
            ++(edge.observation.kind == EdgeKind::Ring ? count.rings : count.wires);
            ++count.perSector[static_cast<std::size_t>(edge.sector)];
        }
    }
    return count;
}

} // namespace

namespace {

// The wires shine brighter than the beds on both sides and have no colour.
// Looked for across each border, away from the straight wires.
std::array<double, 6> measureWireRadii(const cv::Mat &picture, const CameraModel &model)
{
    constexpr double kStep = 0.05; // mm
    constexpr double kAngleStep = 3; // degrees
    constexpr double kAwayFromStraightWires = 2.5; // degrees
    constexpr float kMinContrast = 15; // gray levels above the beds on both sides
    constexpr double kWireWidth = 1; // mm, a little more than that of real ones
    constexpr std::size_t kMinPlaces = 10;
    constexpr double kMaxOffset = 2.5; // mm; farther off it isn't the wire

    cv::Mat3f colors;
    picture.convertTo(colors, CV_32F);
    cv::GaussianBlur(colors, colors, cv::Size(3, 3), 0);
    std::array<cv::Mat1f, 3> channels;
    cv::split(colors, channels.data());
    cv::Mat1f wireLike = (channels[0] + channels[1] + channels[2]) / 3;
    wireLike -= cv::abs(channels[2] - channels[1]);

    std::array<double, 6> radii = kNominalWireRadii;
    // The inner bull is too small, and where its red meets the green the
    // colours cancel out and look like a wire. Its wire is taken to be as far
    // off as the next one.
    for (std::size_t i = 1; i < radii.size(); ++i) {
        const double nominal = kNominalWireRadii[i];
        constexpr double reach = 3; // mm
        std::vector<double> offsets;
        for (double angle = 0; angle < 360; angle += kAngleStep) {
            const double beyond = std::fmod(angle + common::kSectorAngle / 2, common::kSectorAngle);
            if (std::min(beyond, common::kSectorAngle - beyond) < kAwayFromStraightWires) {
                continue;
            }
            cv::Mat1f mapX(1, static_cast<int>(2 * reach / kStep));
            cv::Mat1f mapY(mapX.size());
            for (int n = 0; n < mapX.cols; ++n) {
                const cv::Point2d pixel = model.project(common::boardPositionAt(nominal - reach + n * kStep, angle));
                mapX(n) = static_cast<float>(pixel.x);
                mapY(n) = static_cast<float>(pixel.y);
            }
            cv::Mat1f profile;
            cv::remap(wireLike, profile, mapX, mapY, cv::INTER_CUBIC, cv::BORDER_CONSTANT, cv::Scalar(-1000));
            cv::Point brightest;
            double lowest = 0;
            double peak = 0;
            cv::minMaxLoc(profile, &lowest, &peak, nullptr, &brightest);
            // Brighter than both sides, not just the edge of a white bed.
            const int side = static_cast<int>(kWireWidth / kStep);
            if (brightest.x >= side && brightest.x < profile.cols - side && lowest > -1000 // entirely in the picture
                && peak - std::max(profile(brightest.x - side), profile(brightest.x + side)) > kMinContrast) {
                offsets.push_back(brightest.x * kStep - reach);
            }
        }
        if (offsets.size() >= kMinPlaces) {
            const double offset = medianOf(offsets);
            if (std::abs(offset) < kMaxOffset) {
                radii[i] = nominal + offset;
            }
        }
    }
    radii[0] += radii[1] - kNominalWireRadii[1];
    for (std::size_t i = 1; i < radii.size(); ++i) {
        if (radii[i] <= radii[i - 1]) {
            return kNominalWireRadii; // something else was taken for a wire
        }
    }
    return radii;
}

CalibrationResult findCalibration(const cv::Mat &picture)
{
    if (picture.empty() || picture.type() != CV_8UC3) {
        return { std::nullopt, "no usable picture" };
    }
    const cv::Point2d center = findBoardCenter(picture);
    if (!cv::Rect2d(0, 0, picture.cols, picture.rows).contains(center)) {
        return { std::nullopt, "no dartboard found" };
    }
    const cv::Mat3f balanced = balanceColors(picture, center);
    EdgeImages images;
    cv::cvtColor(balanced, images.gray, cv::COLOR_BGR2GRAY);
    cv::Mat1f green;
    cv::Mat1f red;
    cv::extractChannel(balanced, green, 1);
    cv::extractChannel(balanced, red, 2);
    cv::absdiff(red, green, images.color);

    // Refine every candidate a bit, the right one then matches most edges.
    FittedModel best;
    std::size_t bestCount = 0;
    for (const CameraModel &rough : findRoughModels(balanced, center)) {
        FittedModel candidate { alignSectors(images.gray, rough) };
        for (const double reach : { 12.0, 8.0, 5.0 }) {
            fitModel(candidate, findEdges(images, candidate.camera, reach).getObservations(),
                     reach < 12 ? LensDetail::Rough : LensDetail::None);
        }
        const EdgeCount good = countGoodEdges(findEdges(images, candidate.camera, 5), candidate);
        // The wires match at any size, only the rings tell the right one.
        const std::size_t count = std::min(good.wires, good.rings);
        if (count > bestCount) {
            best = candidate;
            bestCount = count;
        }
    }
    if (bestCount == 0) {
        return { std::nullopt, "no dartboard found" };
    }
    EdgeSearch search;
    for (int i = 0; i < 3; ++i) {
        search = findEdges(images, best.camera, 4);
        fitModel(best, search.getObservations(), LensDetail::Fine);
    }

    CameraCalibration calibration;
    const EdgeCount good = countGoodEdges(search, best);
    const double ringShare = static_cast<double>(good.rings) / static_cast<double>(search.expectedRings);
    calibration.visibleShare = static_cast<double>(good.rings + good.wires) / static_cast<double>(search.expected);
    std::vector<double> pixels;
    std::vector<double> millimetres;
    for (const FoundEdge &edge : search.found) {
        const double error = std::abs(best.getError(edge.observation));
        pixels.push_back(error);
        millimetres.push_back(error / edge.pixelsPerMillimetre);
    }
    calibration.errorPixels = medianOf(pixels);
    calibration.errorMillimetres = medianOf(millimetres);
    if (calibration.visibleShare < kMinVisibleShare || ringShare < kMinRingShare
        || good.getVisibleSectors() < kMinVisibleSectors
        || calibration.errorPixels > kMaxErrorPixels * getPixelScale(picture.size())) {
        return { std::nullopt, "the board can't be seen clearly enough" };
    }

    const NumberRingReading reading = readNumberRing(picture, best.camera);
    calibration.numberCertainty = reading.certainty;
    if (reading.certainty < kMinNumberCertainty) {
        return { std::nullopt, "the numbers around the board can't be read" };
    }
    calibration.model = best.camera.withBoardTurned(reading.steps * common::kSectorAngle);
    calibration.model.wireRadii = measureWireRadii(picture, calibration.model);
    return { calibration, {} };
}

} // namespace

CalibrationResult calibrateCamera(const cv::Mat &picture)
{
    CalibrationResult result = findCalibration(picture);
    if (picture.empty() || picture.type() != CV_8UC3) {
        return result;
    }
    // In the dark a calibration may seem to work but be off by centimetres.
    const cv::Mat1b region = result.calibration ? findBoardRegion(result.calibration->model, 0)
                                                : cv::Mat1b(picture.size(), 255);
    if (findWhiteLevel(picture, region) < kMinWhiteLevel) {
        result = { std::nullopt, "the picture is too dark", true };
    }
    return result;
}

} // namespace dartomat::detection

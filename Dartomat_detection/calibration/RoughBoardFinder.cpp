#include "calibration/RoughBoardFinder.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <optional>

#include <opencv2/core.hpp>
#include <opencv2/imgproc.hpp>

#include "calibration/ModelFitter.h"

namespace dartomat::detection {

namespace {

constexpr float kWhiteLevel = 200;

struct EdgePoint
{
    cv::Point2f position;
    cv::Point2f normal;
};

std::vector<EdgePoint> findStrongEdges(const cv::Mat &gray)
{
    constexpr double kShare = 0.1; // of all pixels
    cv::Mat1f dx;
    cv::Mat1f dy;
    cv::Sobel(gray, dx, CV_32F, 1, 0);
    cv::Sobel(gray, dy, CV_32F, 0, 1);
    cv::Mat1f strength;
    cv::magnitude(dx, dy, strength);

    std::vector<float> sorted(strength.begin(), strength.end());
    const auto limit =
        sorted.begin() + static_cast<std::ptrdiff_t>((1.0 - kShare) * static_cast<double>(sorted.size()));
    std::nth_element(sorted.begin(), limit, sorted.end());

    std::vector<EdgePoint> edges;
    for (int y = 0; y < strength.rows; ++y) {
        for (int x = 0; x < strength.cols; ++x) {
            const float value = strength(y, x);
            if (value > *limit) {
                edges.push_back({ cv::Point2f(static_cast<float>(x), static_cast<float>(y)),
                                  cv::Point2f(dx(y, x), dy(y, x)) / value });
            }
        }
    }
    return edges;
}

// Ellipse as a symmetric matrix C with p' C p = 0 for its points, negative inside.
std::optional<cv::Matx33d> fitEllipse(const std::vector<cv::Point2d> &points)
{
    cv::Point2d mean;
    for (const cv::Point2d &point : points) {
        mean += point;
    }
    mean /= static_cast<double>(points.size());
    double spread = 0;
    for (const cv::Point2d &point : points) {
        spread += cv::norm(point - mean);
    }
    spread /= static_cast<double>(points.size());
    if (spread < 1) {
        return std::nullopt;
    }

    cv::Matx66d products;
    for (const cv::Point2d &point : points) {
        const cv::Point2d p = (point - mean) / spread;
        const cv::Vec6d row(p.x * p.x, p.x * p.y, p.y * p.y, p.x, p.y, 1);
        products += row * row.t();
    }
    cv::Vec6d values;
    cv::Matx66d vectors;
    cv::eigen(products, values, vectors); // descending
    const auto v = vectors.row(5);
    if (v(0) * v(2) - v(1) * v(1) / 4 <= 0) {
        return std::nullopt; // not an ellipse
    }
    const cv::Matx33d local(v(0), v(1) / 2, v(3) / 2, v(1) / 2, v(2), v(4) / 2, v(3) / 2, v(4) / 2, v(5));
    const cv::Matx33d toLocal(1 / spread, 0, -mean.x / spread, 0, 1 / spread, -mean.y / spread, 0, 0, 1);
    cv::Matx33d ellipse = toLocal.t() * local * toLocal;
    if (ellipse(0, 0) < 0) {
        ellipse = -ellipse;
    }
    return ellipse;
}

double distanceTo(const cv::Matx33d &ellipse, const cv::Point2d &point)
{
    const cv::Vec3d p(point.x, point.y, 1);
    const cv::Vec3d g = ellipse * p;
    return std::abs(p.dot(g)) / (2 * std::hypot(g[0], g[1]) + 1e-12);
}

struct Ellipse
{
    cv::Matx33d matrix;
    std::size_t support = 0;
};

// The ellipse through as many of the points as possible (RANSAC).
// The scale is getPixelScale() of the picture.
std::optional<Ellipse> findEllipse(const std::vector<cv::Point2d> &points, cv::RNG &random, double scale)
{
    constexpr int kAttempts = 2000;
    const double tolerance = 3 * scale; // pixels
    constexpr std::size_t kMinSupport = 40; // of 360 directions

    const auto pointsOn = [&points, tolerance](const cv::Matx33d &ellipse) {
        std::vector<cv::Point2d> result;
        std::copy_if(points.begin(), points.end(), std::back_inserter(result),
                     [&ellipse, tolerance](const cv::Point2d &point) { return distanceTo(ellipse, point) < tolerance; });
        return result;
    };

    std::vector<cv::Point2d> best;
    for (int i = 0; i < kAttempts && points.size() >= kMinSupport; ++i) {
        std::vector<cv::Point2d> sample(5);
        for (cv::Point2d &point : sample) {
            point = points[static_cast<std::size_t>(random.uniform(0, static_cast<int>(points.size())))];
        }
        if (const auto ellipse = fitEllipse(sample)) {
            std::vector<cv::Point2d> support = pointsOn(*ellipse);
            if (support.size() > best.size()) {
                best = std::move(support);
            }
        }
    }
    if (best.size() < kMinSupport) {
        return std::nullopt;
    }
    const auto ellipse = fitEllipse(best);
    return ellipse ? std::optional<Ellipse>({ *ellipse, best.size() }) : std::nullopt;
}

bool isColored(const cv::Vec3f &pixel)
{
    const float blue = pixel[0];
    const float green = pixel[1];
    const float red = pixel[2];
    const float brightest = std::max({ blue, green, red });
    return brightest > 25
        && (red - std::max(green, blue) > 0.18F * (brightest + 15)
            || green - std::max(red, blue) > 0.08F * (brightest + 15));
}

// Where the picture is red or green, without single noisy pixels.
cv::Mat1b findColoredBeds(const cv::Mat3f &picture, double scale)
{
    cv::Mat1b colored(picture.size());
    std::transform(picture.begin(), picture.end(), colored.begin(),
                   [](const cv::Vec3f &pixel) { return static_cast<unsigned char>(isColored(pixel) ? 255 : 0); });
    cv::medianBlur(colored, colored, std::max(3, 2 * cvRound(2.5 * scale - 0.5) + 1)); // 5 at 1280x720
    return colored;
}

// Looks from the center in all directions and notes where a coloured bed ends.
std::vector<cv::Point2d> findOuterColorEdges(const cv::Mat1b &colored, const cv::Point2d &center, double scale)
{
    const int firstDistance = cvRound(40 * scale); // beyond the bull
    std::vector<cv::Point2d> edges;
    for (int angle = 0; angle < 360; ++angle) {
        const double radians = angle * std::numbers::pi / 180.0;
        const cv::Point2d direction(std::cos(radians), std::sin(radians));
        int run = 0;
        for (int distance = firstDistance;; ++distance) {
            const cv::Point2d point = center + direction * distance;
            const cv::Point pixel(cvRound(point.x), cvRound(point.y));
            if (!cv::Rect(0, 0, colored.cols, colored.rows).contains(pixel)) {
                break;
            }
            if (colored(pixel) != 0) {
                ++run;
            } else {
                if (run >= 3) {
                    edges.push_back(point - direction * 0.5);
                }
                run = 0;
            }
        }
    }
    return edges;
}

// Maps board millimetres to the picture so that the circle of this radius
// becomes the ellipse and (0, 0) the center. Turned arbitrarily.
std::optional<cv::Matx33d> homographyFrom(const cv::Matx33d &ellipse, const cv::Point2d &center, double radius)
{
    // First stretch the ellipse to a unit circle ...
    const cv::Matx22d shape = ellipse.get_minor<2, 2>(0, 0);
    const cv::Vec2d middle = -(shape.inv() * cv::Vec2d(ellipse(0, 2), ellipse(1, 2)));
    const cv::Vec3d m(middle[0], middle[1], 1);
    const cv::Matx22d scaled = shape * (-1.0 / m.dot(ellipse * m));
    const double a = std::sqrt(scaled(0, 0));
    const double b = scaled(0, 1) / a;
    const double d = std::sqrt(scaled(1, 1) - b * b);
    const cv::Matx33d toCircle(a, b, -(a * middle[0] + b * middle[1]), 0, d, -d * middle[1], 0, 0, 1);

    // ... then move the center to the middle while keeping the circle.
    const cv::Vec3d seen = toCircle * cv::Vec3d(center.x, center.y, 1);
    const double offset = std::hypot(seen[0], seen[1]);
    if (!(offset < 0.9)) {
        return std::nullopt;
    }
    const double c = offset > 0 ? seen[0] / offset : 1;
    const double s = offset > 0 ? seen[1] / offset : 0;
    const cv::Matx33d turn(c, s, 0, -s, c, 0, 0, 0, 1);
    const double shrink = std::sqrt(1 - offset * offset);
    const cv::Matx33d move(1, 0, -offset, 0, shrink, 0, -offset, 0, 1);
    const cv::Matx33d toBoard = cv::Matx33d::diag({ radius, -radius, 1 }) * turn.t() * move * turn * toCircle;
    return toBoard.inv();
}

// The camera that sees the board as the homography says.
CameraModel modelFrom(const cv::Matx33d &homography, const cv::Size &pictureSize)
{
    const cv::Matx33d toMiddle(1, 0, -(pictureSize.width - 1) / 2.0, 0, 1, -(pictureSize.height - 1) / 2.0, 0, 0, 1);
    const cv::Matx33d h = toMiddle * homography;
    // The board's axes are at right angles and equally long, which gives two
    // equations for the squared focal length.
    const cv::Vec2d factors(h(2, 0) * h(2, 1), h(2, 0) * h(2, 0) - h(2, 1) * h(2, 1));
    const cv::Vec2d values(-(h(0, 0) * h(0, 1) + h(1, 0) * h(1, 1)),
                           h(0, 1) * h(0, 1) + h(1, 1) * h(1, 1) - h(0, 0) * h(0, 0) - h(1, 0) * h(1, 0));
    const double squared = factors.dot(values) / std::max(factors.dot(factors), 1e-30);

    CameraModel model;
    model.pictureSize = pictureSize;
    model.focalLength =
        std::clamp(std::sqrt(std::max(squared, 0.0)), 0.35 * pictureSize.width, 3.0 * pictureSize.width);

    cv::Matx33d pose = cv::Matx33d::diag({ 1 / model.focalLength, 1 / model.focalLength, 1 }) * h;
    pose *= 1.0 / std::sqrt(cv::norm(pose.col(0)) * cv::norm(pose.col(1)));
    if (pose(2, 2) < 0) {
        pose = -pose; // the board is in front of the camera
    }
    const cv::Vec3d x(pose(0, 0), pose(1, 0), pose(2, 0));
    const cv::Vec3d y(pose(0, 1), pose(1, 1), pose(2, 1));
    const cv::Vec3d z = x.cross(y);
    const cv::Matx33d axes(x[0], y[0], z[0], x[1], y[1], z[1], x[2], y[2], z[2]);
    cv::Matx31d w;
    cv::Matx33d u;
    cv::Matx33d vt;
    cv::SVD::compute(axes, w, u, vt);
    model.rotation = u * vt; // the nearest true rotation
    model.translation = cv::Vec3d(pose(0, 2), pose(1, 2), pose(2, 2));

    // Even out what the rounding to a true camera changed.
    std::vector<Observation> observations;
    for (const double radius : { 0.0, common::kTrebleOuterRadius, common::kDoubleOuterRadius }) {
        for (int angle = 0; angle < 360; angle += 30) {
            const common::BoardPosition board = common::boardPositionAt(radius, angle);
            const cv::Vec3d seen = homography * cv::Vec3d(board.x, board.y, 1);
            const cv::Point2d pixel(seen[0] / seen[2], seen[1] / seen[2]);
            observations.push_back({ board, pixel, { 1, 0 }, EdgeKind::None, {} });
            observations.push_back({ board, pixel, { 0, 1 }, EdgeKind::None, {} });
        }
    }
    FittedModel fitted { model };
    fitModel(fitted, observations, LensDetail::None);
    return fitted.camera;
}

} // namespace

cv::Point2d findBoardCenter(const cv::Mat &picture)
{
    // The voting works at half the size of a 1280x720 picture, whatever the
    // camera's is.
    const double reduction = 0.5 / getPixelScale(picture.size());
    constexpr int kCellSize = 4;
    constexpr int kLineLength = 300;
    constexpr int kLineStep = 3;
    constexpr int kSkipped = 12; // an edge's own surroundings say nothing

    cv::Mat gray;
    cv::cvtColor(picture, gray, cv::COLOR_BGR2GRAY);
    cv::resize(gray, gray, {}, reduction, reduction, reduction < 1 ? cv::INTER_AREA : cv::INTER_LINEAR);
    cv::GaussianBlur(gray, gray, { 3, 3 }, 0);
    const std::vector<EdgePoint> edges = findStrongEdges(gray);

    // Every edge votes for all places it points to; the 20 wires agree on one.
    cv::Mat1f votes = cv::Mat1f::zeros(gray.rows / kCellSize + 1, gray.cols / kCellSize + 1);
    for (const EdgePoint &edge : edges) {
        const cv::Point2f along(-edge.normal.y, edge.normal.x);
        for (int distance = kSkipped; distance <= kLineLength; distance += kLineStep) {
            for (const float side : { -1.0F, 1.0F }) {
                const cv::Point2f point = (edge.position + along * (side * static_cast<float>(distance))) / kCellSize;
                const cv::Point cell(cvRound(point.x), cvRound(point.y));
                if (cell.x >= 0 && cell.y >= 0 && cell.x < votes.cols && cell.y < votes.rows) {
                    ++votes(cell);
                }
            }
        }
    }
    cv::GaussianBlur(votes, votes, { 5, 5 }, 0);
    cv::Point best;
    cv::minMaxLoc(votes, nullptr, nullptr, nullptr, &best);

    // Then the point closest to all lines that nearly meet there.
    cv::Vec2d center(best.x * kCellSize, best.y * kCellSize);
    for (const double tolerance : { 8.0, 5.0, 3.0, 3.0 }) {
        cv::Matx22d products;
        cv::Vec2d sums;
        for (const EdgePoint &edge : edges) {
            const cv::Vec2d normal(edge.normal.x, edge.normal.y);
            const cv::Vec2d offset = center - cv::Vec2d(edge.position.x, edge.position.y);
            const double distance = cv::norm(offset);
            if (std::abs(offset.dot(normal)) < tolerance && distance > 20 && distance < 200) {
                products += normal * normal.t();
                sums += normal * normal.dot(cv::Vec2d(edge.position.x, edge.position.y));
            }
        }
        if (cv::determinant(products) < 1) {
            break;
        }
        center = products.inv() * sums;
    }
    // Pixel centers have whole-numbered coordinates in both sizes.
    return { (center[0] + 0.5) / reduction - 0.5, (center[1] + 0.5) / reduction - 0.5 };
}

cv::Mat balanceColors(const cv::Mat &picture, const cv::Point2d &center)
{
    constexpr double kWhiteShare = 0.3;
    cv::Mat3f balanced;
    picture.convertTo(balanced, CV_32F);
    cv::GaussianBlur(balanced, balanced, { 3, 3 }, 0);

    // Around the bull nearly half of the area is white bed.
    const double scale = getPixelScale(picture.size());
    const int width = cvRound(300 * scale);
    const int height = cvRound(200 * scale);
    const cv::Rect area = cv::Rect(cvRound(center.x) - width / 2, cvRound(center.y) - height / 2, width, height)
        & cv::Rect(0, 0, picture.cols, picture.rows);
    std::vector<cv::Vec3f> pixels;
    for (int y = area.y; y < area.br().y; ++y) {
        for (int x = area.x; x < area.br().x; ++x) {
            pixels.push_back(balanced(y, x));
        }
    }
    if (pixels.empty()) {
        return balanced;
    }
    const auto count = std::max<std::ptrdiff_t>(
        1, static_cast<std::ptrdiff_t>(kWhiteShare * static_cast<double>(pixels.size())));
    const auto brighter = [](const cv::Vec3f &a, const cv::Vec3f &b) {
        return a[0] + a[1] + a[2] > b[0] + b[1] + b[2];
    };
    std::nth_element(pixels.begin(), pixels.begin() + (count - 1), pixels.end(), brighter);
    cv::Vec3d white;
    for (auto pixel = pixels.begin(); pixel != pixels.begin() + count; ++pixel) {
        white += cv::Vec3d(*pixel);
    }
    white /= static_cast<double>(count);

    cv::Vec3f factors;
    for (int i = 0; i < 3; ++i) {
        factors[i] = kWhiteLevel / std::max(static_cast<float>(white[i]), 1.0F);
    }
    for (cv::Vec3f &pixel : balanced) {
        pixel = pixel.mul(factors);
    }
    return balanced;
}

std::vector<CameraModel> findRoughModels(const cv::Mat &balancedPicture, const cv::Point2d &center)
{
    constexpr int kMaxEllipses = 3;
    const double scale = getPixelScale(balancedPicture.size());
    const double sameEllipse = 8 * scale; // pixels
    std::vector<cv::Point2d> points
        = findOuterColorEdges(findColoredBeds(balancedPicture, scale), center, scale);
    cv::RNG random(1); // the same picture always gives the same result
    std::vector<CameraModel> models;
    for (int i = 0; i < kMaxEllipses; ++i) {
        const auto ellipse = findEllipse(points, random, scale);
        if (!ellipse) {
            break;
        }
        // It may be either ring, e.g. if the other one is mostly hidden.
        for (const double radius : { common::kDoubleOuterRadius, common::kTrebleOuterRadius }) {
            if (const auto homography = homographyFrom(ellipse->matrix, center, radius)) {
                models.push_back(modelFrom(*homography, balancedPicture.size()));
            }
        }
        std::erase_if(points, [&ellipse, sameEllipse](const cv::Point2d &point) {
            return distanceTo(ellipse->matrix, point) < sameEllipse;
        });
    }
    return models;
}

} // namespace dartomat::detection

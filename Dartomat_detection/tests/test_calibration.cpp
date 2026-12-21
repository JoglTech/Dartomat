// Unit tests for calibration/: with a drawn board, where the right answer is
// known exactly, and with pictures of the real one (three darts in it).

#include <atomic>
#include <cmath>
#include <memory>
#include <mutex>
#include <vector>

#include <opencv2/calib3d.hpp>
#include <opencv2/core.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>

#include "calibration/AutoCalibration.h"
#include "calibration/BoardCalibrator.h"
#include "calibration/NumberRing.h"
#include "tests/TestCameras.h"
#include "tests/TestSupport.h"
#include "vision/DartDetector.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

// A camera at the given place, looking at the bull.
CameraModel cameraAt(const cv::Vec3d &position, double focalLength, double distortion)
{
    const cv::Vec3d forward = cv::normalize(-position);
    const cv::Vec3d right = cv::normalize(forward.cross(cv::Vec3d(0, 0, 1)));
    const cv::Vec3d down = forward.cross(right);
    CameraModel model;
    model.pictureSize = { 1280, 720 };
    model.focalLength = focalLength;
    model.distortion = distortion;
    model.rotation = cv::Matx33d(right[0], right[1], right[2], down[0], down[1], down[2], forward[0], forward[1],
                                 forward[2]);
    model.translation = -(model.rotation * position);
    return model;
}

cv::Vec3b colorOf(const common::BoardPosition &position, const cv::Mat1b &numbers)
{
    const double radius = std::hypot(position.x, position.y);
    if (radius >= common::kDoubleOuterRadius) {
        const cv::Point pixel(cvRound(position.x) + numbers.cols / 2, numbers.rows / 2 - cvRound(position.y));
        const bool inside = cv::Rect(0, 0, numbers.cols, numbers.rows).contains(pixel);
        const auto value = static_cast<unsigned char>(inside ? std::max<int>(numbers(pixel), 15) : 15);
        return { value, value, value };
    }
    const cv::Vec3b red(50, 40, 180);
    const cv::Vec3b green(60, 130, 30);
    const common::BoardField field = common::fieldAt(position);
    bool blackSector = false;
    for (std::size_t i = 0; i < common::kSectorOrder.size(); i += 2) {
        blackSector = blackSector || common::kSectorOrder[i] == field.sector;
    }
    switch (field.ring) {
    case common::Ring::InnerBull:
        return red;
    case common::Ring::OuterBull:
        return green;
    case common::Ring::Double:
    case common::Ring::Treble:
        return blackSector ? red : green;
    default:
        return blackSector ? cv::Vec3b(20, 20, 20) : cv::Vec3b(200, 210, 210);
    }
}

// The number ring from above, 1 pixel per millimetre.
cv::Mat1b drawNumbers()
{
    cv::Mat1b ring = cv::Mat1b::zeros(480, 480);
    for (int i = 0; i < common::kSectorCount; ++i) {
        const double angle = i * common::kSectorAngle;
        const cv::Mat1b number =
            drawRingNumber(common::kSectorOrder[static_cast<std::size_t>(i)], angle <= 90 || angle >= 270);
        cv::Mat1b layer = cv::Mat1b::zeros(ring.size());
        number.copyTo(layer(cv::Rect((layer.cols - number.cols) / 2, layer.rows / 2 - 206 - number.rows / 2,
                                     number.cols, number.rows)));
        const cv::Point2f middle(static_cast<float>(ring.cols) / 2, static_cast<float>(ring.rows) / 2);
        cv::warpAffine(layer, layer, cv::getRotationMatrix2D(middle, -angle, 1), layer.size());
        ring = cv::max(ring, layer);
    }
    return ring;
}

cv::Mat drawBoard(const CameraModel &model)
{
    constexpr int kSamples = 3; // per pixel and direction, for smooth edges
    const cv::Mat1b numbers = drawNumbers();
    cv::Mat3b picture(model.pictureSize);
    picture.forEach([&](cv::Vec3b &pixel, const int *place) {
        cv::Vec3d sum;
        for (int i = 0; i < kSamples * kSamples; ++i) {
            const cv::Point2d point(place[1] + (i % kSamples + 0.5) / kSamples - 0.5,
                                    place[0] + (i / kSamples + 0.5) / kSamples - 0.5);
            sum += cv::Vec3d(colorOf(model.toBoard(point), numbers));
        }
        pixel = cv::Vec3b(sum / (kSamples * kSamples));
    });
    cv::Mat noise(picture.size(), CV_16SC3);
    cv::theRNG().state = 1;
    cv::randn(noise, cv::Scalar::all(0), cv::Scalar::all(4));
    cv::Mat result;
    cv::add(picture, noise, result, cv::noArray(), CV_8UC3);
    return result;
}

// The largest distance on the board between what two models say (mm).
double largestDifference(const CameraModel &truth, const CameraModel &model)
{
    double largest = 0;
    for (int angle = 0; angle < 360; angle += 15) {
        for (const double radius : { 10.0, 60.0, 103.0, 166.0 }) {
            const common::BoardPosition position = common::boardPositionAt(radius, angle);
            const common::BoardPosition seen = model.toBoard(truth.project(position));
            largest = std::max(largest, std::hypot(seen.x - position.x, seen.y - position.y));
        }
    }
    return largest;
}

cv::Mat loadPicture(int camera)
{
    const cv::Mat picture = cv::imread(std::string(TEST_DATA_DIR "/board-cam") + std::to_string(camera) + ".jpg");
    expect(!picture.empty(), "test picture can be read");
    return picture;
}

void testModel()
{
    const CameraModel model = cameraAt({ -300, -180, 240 }, 700, 0.05);
    expect(largestDifference(model, model) < 1e-6, "board to picture and back");
    expect(cv::norm(model.getCameraPosition() - cv::Vec3d(-300, -180, 240)) < 1e-9, "the camera's position");
    CameraModel lens = model;
    lens.centerOffset = { -18, 6 };
    lens.outerDistortion = -0.2;
    lens.tangentialDistortion = { 0.002, 0.004 };
    expect(largestDifference(lens, lens) < 1e-3, "and back with every kind of distortion");
    const ViewRay ray = model.getViewRay(model.project(cv::Vec3d(50, 60, 20)));
    expect(cv::norm((cv::Vec3d(50, 60, 20) - ray.origin).cross(ray.direction)) < 1e-6,
           "a line of sight passes through what is seen");
    CameraModel wires = model;
    wires.wireRadii = { 7, 17, 98, 108, 161, 171 };
    const auto standard = [&wires](double radius) {
        const common::BoardPosition position = wires.toStandardBoard(common::boardPositionAt(radius, 30));
        return std::hypot(position.x, position.y);
    };
    expect(std::abs(standard(171) - 170) < 1e-9 && std::abs(standard(98) - 99) < 1e-9, "the wires are the borders");
    expect(standard(170.5) < 170 && standard(160.9) < 162 && standard(161.1) > 162, "on the right side of them");
    expect(std::abs(standard(180) - 179) < 1e-9 && standard(0) == 0, "outside and in the middle");
    const auto before = model.project(common::boardPositionAt(100, 36));
    const auto after = model.withBoardTurned(36).project(common::boardPositionAt(100, 0));
    expect(cv::norm(before - after) < 1e-9, "turning is clockwise");
}

void testDrawnBoard()
{
    CameraModel cheapLens = cameraAt({ 300, -180, 240 }, 700, 0.12);
    cheapLens.centerOffset = { -18, 6 };
    cheapLens.outerDistortion = -0.2;
    cheapLens.tangentialDistortion = { 0.002, 0.004 };
    const std::vector<CameraModel> cameras {
        cameraAt({ -300, -180, 240 }, 700, 0.05), // like ours
        cameraAt({ 0, 330, 250 }, 720, 0), // from above
        cameraAt({ 350, 100, 350 }, 800, -0.08), // from the right, farther away
        cameraAt({ 40, -60, 600 }, 1000, 0), // nearly from the front
        cheapLens,
    };
    for (std::size_t i = 0; i < cameras.size(); ++i) {
        const std::string name = "drawn board " + std::to_string(i + 1);
        const CalibrationResult result = calibrateCamera(drawBoard(cameras[i]));
        expect(result.calibration.has_value(), name + " is recognized: " + result.problem);
        if (result.calibration) {
            expect(result.calibration->model.wireRadii == kNominalWireRadii, name + " has no wires to measure");
            const double difference = largestDifference(cameras[i], result.calibration->model);
            expect(difference < 0.5, name + " is off by " + std::to_string(difference) + " mm");
        }
    }
}

void testRealBoard()
{
    // Where the middle of the double 20 is in the pictures, and the ends of
    // the three darts, read off by eye.
    const std::vector<cv::Point2d> double20 { { 434, 217 }, { 615, 509 }, { 847, 187 } };
    const std::vector<std::vector<cv::Point2d>> darts { { { 505, 200.75 }, { 516.75, 461.75 }, { 866.25, 230.25 } },
                                                        { { 796.25, 206.25 }, { 408, 212 }, { 697.75, 419.75 } },
                                                        { { 620.75, 319.5 }, { 685, 257 }, { 596.5, 221 } } };
    std::vector<CameraModel> models;
    for (int camera = 1; camera <= 3; ++camera) {
        const std::string name = "camera " + std::to_string(camera);
        const CalibrationResult result = calibrateCamera(loadPicture(camera));
        expect(result.calibration.has_value(), name + " is calibrated: " + result.problem);
        if (!result.calibration) {
            return;
        }
        expect(result.calibration->errorMillimetres < 0.7, name + " matches the wires");
        // The coloured rings of this board end a millimetre before the wires.
        const auto &radii = result.calibration->model.wireRadii;
        expect(std::abs(radii[2] - 98) < 0.5 && std::abs(radii[5] - 170.8) < 0.5, name + " finds the round wires");
        const CameraModel &model = result.calibration->model;
        const cv::Point2d seen = model.project(common::boardPositionAt(166, 0));
        expect(cv::norm(seen - double20[static_cast<std::size_t>(camera - 1)]) < 6, name + " finds the 20");
        models.push_back(model);
    }

    // Independent of the wires: the cameras' lines of sight to the same dart
    // must meet.
    for (const auto &dart : darts) {
        cv::Matx33d products;
        cv::Vec3d sums;
        std::vector<ViewRay> rays;
        for (std::size_t i = 0; i < models.size(); ++i) {
            rays.push_back(models[i].getViewRay(dart[i]));
            const cv::Matx33d across = cv::Matx33d::eye() - rays.back().direction * rays.back().direction.t();
            products += across;
            sums += across * rays.back().origin;
        }
        const cv::Vec3d meeting = products.inv() * sums;
        for (const ViewRay &ray : rays) {
            const double distance = cv::norm((meeting - ray.origin).cross(ray.direction));
            expect(distance < 3, "lines of sight miss each other by " + std::to_string(distance) + " mm");
        }
    }
}

void testPartlyHiddenBoard()
{
    // Somebody stands in front of it. Calibrating with what is left would be
    // several millimetres off on the hidden side.
    for (int camera = 1; camera <= 3; ++camera) {
        for (const bool left : { true, false }) {
            cv::Mat hidden = loadPicture(camera);
            hidden.colRange(left ? 0 : 640, left ? 640 : 1280) = cv::Scalar(90, 110, 160);
            expect(!calibrateCamera(hidden).calibration, "half of the board hidden");
        }
    }
}

void testNoBoard()
{
    expect(!calibrateCamera({}).calibration, "no picture");
    const cv::Mat black = cv::Mat::zeros(720, 1280, CV_8UC3);
    expect(!calibrateCamera(black).calibration, "a black picture");
    cv::Mat noise = black.clone();
    cv::randu(noise, cv::Scalar::all(0), cv::Scalar::all(255));
    const CalibrationResult result = calibrateCamera(noise);
    expect(!result.calibration && !result.problem.empty(), "noise, with a reason");

    cv::Mat withoutNumbers = drawBoard(cameraAt({ 0, 330, 250 }, 720, 0));
    const CameraModel model = cameraAt({ 0, 330, 250 }, 720, 0);
    withoutNumbers.forEach<cv::Vec3b>([&model](cv::Vec3b &pixel, const int *place) {
        const common::BoardPosition position = model.toBoard(cv::Point2d(place[1], place[0]));
        if (std::hypot(position.x, position.y) > 180) {
            pixel = { 15, 15, 15 };
        }
    });
    expect(!calibrateCamera(withoutNumbers).calibration, "never guesses the 20 without numbers");
}

void testCalibratesByItself()
{
    const auto control = std::make_shared<PictureCamera::Control>();
    control->show(cv::Mat::zeros(720, 1280, CV_8UC3)); // light still off
    std::vector<std::unique_ptr<CameraSource>> sources;
    sources.push_back(std::make_unique<PictureCamera>(control));
    CameraGroup cameras(std::move(sources), std::chrono::milliseconds(10));
    AutoCalibration calibration(cameras, std::chrono::milliseconds(10));
    std::atomic<bool> moved { false };
    std::atomic<int> failures { 0 };
    std::atomic<int> successes { 0 };
    calibration.setResultHandler([&](std::size_t, const CalibrationResult &result) {
        moved = result.moved;
        ++(result.calibration ? successes : failures);
    });
    cameras.open();
    cameras.start();
    calibration.start();

    expect(waitUntil([&] { return failures >= 2; }, 120000), "keeps trying");
    expect(!calibration.isComplete() && !calibration.getCalibration(0), "not calibrated without a board");
    control->show(loadPicture(1));
    expect(waitUntil([&] { return calibration.isComplete(); }, 120000), "calibrates once the board can be seen");
    expect(waitUntil([&] { return successes == 1; }) && calibration.getCalibration(0), "reports it");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    expect(successes == 1, "and leaves it at that");

    calibration.recalibrate(0);
    expect(waitUntil([&] { return successes == 2; }, 120000) && calibration.isComplete(), "calibrates again on request");
    expect(!moved, "that isn't a moved camera");

    const auto waitForChecks = [] { std::this_thread::sleep_for(std::chrono::seconds(3)); };
    calibration.verify();
    waitForChecks();
    expect(successes == 2, "a camera that wasn't moved keeps its calibration");
    const CameraModel before = calibration.getCalibration(0)->model;
    cv::Mat shifted;
    cv::warpAffine(loadPicture(1), shifted, cv::Matx23d(1, 0, 12, 0, 1, 5), { 1280, 720 });
    control->show(shifted);
    calibration.verify();
    expect(waitUntil([&] { return successes == 3; }, 120000) && moved, "a moved camera is calibrated again");
    const cv::Point2d shift = calibration.getCalibration(0)->model.project(common::BoardPosition { 0, 0 })
        - before.project(common::BoardPosition { 0, 0 });
    expect(cv::norm(shift - cv::Point2d(12, 5)) < 2, "with its new position");

    control->show(cv::Mat(720, 1280, CV_8UC3, cv::Scalar(90, 90, 90)));
    calibration.verify();
    waitForChecks();
    expect(successes == 3 && calibration.isComplete(), "a hidden board doesn't cost the calibration");
    cameras.stop();
    calibration.stop();

    expect(calibrateCamera(cv::Mat(720, 1280, CV_8UC3, cv::Scalar(5, 5, 5))).problem == "the picture is too dark",
           "darkness is named as the reason");
}

void testDetectorCalibrates()
{
    const auto control = std::make_shared<PictureCamera::Control>();
    control->show(loadPicture(2));
    std::vector<std::unique_ptr<CameraSource>> sources;
    sources.push_back(std::make_unique<PictureCamera>(control));
    Logger logger(LogLevel::Error, false);
    DartDetector detector(std::move(sources), logger);
    std::atomic<int> errors { 0 };
    detector.setMessageHandler([&errors](const common::DeviceMessage &) { ++errors; });
    expect(detector.start() && !detector.isCalibrated(), "starts uncalibrated");
    expect(waitUntil([&] { return detector.isCalibrated(); }, 120000), "calibrates itself after the start");
    expect(errors == 0, "without an error message");

    control->available = false; // cable pulled, camera moved ...
    expect(waitUntil([&] { return errors == 1; }), "the lost camera is reported");
    control->show(loadPicture(3));
    control->available = true;
    const auto finds20 = [&detector] {
        const auto calibration = detector.getCalibration(0);
        return calibration
            && cv::norm(calibration->model.project(common::boardPositionAt(166, 0)) - cv::Point2d(847, 187)) < 6;
    };
    expect(waitUntil(finds20, 120000), "a camera that comes back is calibrated anew");
}

} // namespace

int main()
{
    testModel();
    testDrawnBoard();
    testRealBoard();
    testPartlyHiddenBoard();
    testNoBoard();
    testCalibratesByItself();
    testDetectorCalibrates();
    return reportResult();
}

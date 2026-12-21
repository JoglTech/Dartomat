#include "calibration/ModelFitter.h"

#include <array>
#include <cmath>

#include <opencv2/calib3d.hpp>
#include <opencv2/core.hpp>

namespace dartomat::detection {

namespace {

// Focal length, rotation (3), translation (3), ring shift, wire shift, distortion.
constexpr int kParameterCount = 10;
constexpr int kDistortionIndex = kParameterCount - 1;
// Steps of roughly equal effect on the picture.
constexpr std::array<double, kParameterCount> kStepSizes { 1, 1e-3, 1e-3, 1e-3, 0.3, 0.3, 0.3, 0.3, 0.3, 3e-3 };
constexpr double kDerivativeStep = 1e-3; // of a step size
constexpr int kMaxIterations = 30;
constexpr int kMaxDampingAttempts = 8;
constexpr double kConverged = 1e-7; // relative improvement

using Step = cv::Matx<double, kParameterCount, 1>;

FittedModel moved(const FittedModel &model, const Step &step)
{
    const auto change = [&step](int i) { return step(i) * kStepSizes[static_cast<std::size_t>(i)]; };
    FittedModel result = model;
    cv::Matx33d rotation;
    cv::Rodrigues(cv::Vec3d(change(1), change(2), change(3)), rotation);
    result.camera.focalLength += change(0);
    result.camera.rotation = rotation * model.camera.rotation;
    result.camera.translation += cv::Vec3d(change(4), change(5), change(6));
    result.ringShift += change(7);
    result.wireShift += change(8);
    result.camera.distortion += change(kDistortionIndex);
    return result;
}

std::vector<double> errorsOf(const FittedModel &model, const std::vector<Observation> &observations)
{
    std::vector<double> errors;
    errors.reserve(observations.size());
    for (const Observation &observation : observations) {
        errors.push_back(model.getError(observation));
    }
    return errors;
}

// Cauchy loss: quadratic below a pixel, nearly flat far beyond.
double costOf(const std::vector<double> &errors)
{
    double cost = 0;
    for (const double error : errors) {
        cost += std::log1p(error * error);
    }
    return cost;
}

} // namespace

double FittedModel::getError(const Observation &observation) const
{
    double shift = 0;
    if (observation.kind == EdgeKind::Ring) {
        shift = ringShift;
    } else if (observation.kind == EdgeKind::Wire) {
        shift = wireShift;
    }
    const common::BoardPosition board { observation.board.x + shift * observation.shift.x,
                                        observation.board.y + shift * observation.shift.y };
    return (camera.project(board) - observation.pixel).dot(observation.direction);
}

void fitModel(FittedModel &model, const std::vector<Observation> &observations, bool fitDistortion)
{
    std::vector<double> errors = errorsOf(model, observations);
    double cost = costOf(errors);
    double damping = 1e-3;

    // Levenberg-Marquardt with numeric derivatives.
    for (int iteration = 0; iteration < kMaxIterations; ++iteration) {
        std::array<std::vector<double>, kParameterCount> changed;
        for (int i = 0; i < kParameterCount; ++i) {
            Step step = Step::zeros();
            step(i) = kDerivativeStep;
            changed[static_cast<std::size_t>(i)] = errorsOf(moved(model, step), observations);
        }

        cv::Matx<double, kParameterCount, kParameterCount> normal;
        Step gradient;
        for (std::size_t n = 0; n < observations.size(); ++n) {
            const double weight = 1.0 / (1.0 + errors[n] * errors[n]);
            Step row;
            for (int i = 0; i < kParameterCount; ++i) {
                row(i) = i == kDistortionIndex && !fitDistortion
                    ? 0.0
                    : (changed[static_cast<std::size_t>(i)][n] - errors[n]) / kDerivativeStep;
            }
            normal += weight * (row * row.t());
            gradient += weight * errors[n] * row;
        }

        bool improved = false;
        double improvement = 0;
        for (int attempt = 0; attempt < kMaxDampingAttempts && !improved; ++attempt) {
            auto damped = normal;
            for (int i = 0; i < kParameterCount; ++i) {
                // The constant keeps parameters without any effect in place.
                damped(i, i) += damping * normal(i, i) + 1e-9;
            }
            Step step;
            if (cv::solve(damped, -gradient, step, cv::DECOMP_CHOLESKY)) {
                const FittedModel candidate = moved(model, step);
                std::vector<double> candidateErrors = errorsOf(candidate, observations);
                const double candidateCost = costOf(candidateErrors);
                if (candidateCost < cost) { // false for NaN, too
                    improvement = cost - candidateCost;
                    model = candidate;
                    errors = std::move(candidateErrors);
                    cost = candidateCost;
                    damping /= 5;
                    improved = true;
                    continue;
                }
            }
            damping *= 5;
        }
        if (!improved || improvement < kConverged * cost) {
            return;
        }
    }
}

} // namespace dartomat::detection

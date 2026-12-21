#ifndef DARTOMAT_DETECTION_CALIBRATION_AUTOCALIBRATION_H
#define DARTOMAT_DETECTION_CALIBRATION_AUTOCALIBRATION_H

#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include "calibration/BoardCalibrator.h"
#include "vision/CameraGroup.h"

namespace dartomat::detection {

// Calibrates all cameras in the background from their current pictures and
// keeps trying with new ones until each of them has worked.
class AutoCalibration
{
public:
    // Called after every attempt, on the calibration's thread.
    using ResultHandler = std::function<void(std::size_t camera, const CalibrationResult &result)>;

    // The cameras must outlive the calibration.
    explicit AutoCalibration(const CameraGroup &cameras,
                             std::chrono::milliseconds retryInterval = std::chrono::seconds(1));
    ~AutoCalibration();

    // Set before start().
    void setResultHandler(ResultHandler handler);

    void start(); // calibrates all cameras anew
    void stop();

    // Forgets a camera's calibration and makes a new one, e.g. because the
    // camera may have been moved.
    void recalibrate(std::size_t camera);

    std::optional<CameraCalibration> getCalibration(std::size_t camera) const;
    bool isComplete() const;

private:
    struct State
    {
        std::optional<CameraCalibration> calibration;
        std::optional<std::chrono::microseconds> usedPicture; // don't try the same one again
        int request = 0; // tells whether recalibrate() was called meanwhile
    };

    void run();
    void calibrate(std::size_t camera);
    bool isCompleteLocked() const;

    const CameraGroup &mCameras;
    std::chrono::milliseconds mRetryInterval;
    ResultHandler mResultHandler;
    mutable std::mutex mMutex; // guards everything below except the thread
    std::condition_variable mCondition;
    std::vector<State> mStates;
    bool mStopping;
    std::thread mThread;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CALIBRATION_AUTOCALIBRATION_H

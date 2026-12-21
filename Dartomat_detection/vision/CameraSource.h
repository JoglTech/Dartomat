#ifndef DARTOMAT_DETECTION_VISION_CAMERASOURCE_H
#define DARTOMAT_DETECTION_VISION_CAMERASOURCE_H

#include <string>

#include "vision/Frame.h"

namespace dartomat::detection {

// Where one camera's frames come from: a real camera (LiveCamera) or a
// recording (ReplayCamera). Used by one thread at a time.
class CameraSource
{
public:
    virtual ~CameraSource() = default;

    virtual std::string getName() const = 0;

    // Can be called again after close(), e.g. to recover a lost camera.
    virtual bool open() = 0;
    virtual void close() = 0;

    // Waits for the next frame. False if there is none: the camera failed,
    // or isFinished().
    virtual bool read(Frame &frame) = 0;

    // True once a recording has been played to its end.
    virtual bool isFinished() const { return false; }
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_VISION_CAMERASOURCE_H

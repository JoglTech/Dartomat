#ifndef DARTOMAT_COMMON_PROTOCOL_DEVICEMESSAGE_H
#define DARTOMAT_COMMON_PROTOCOL_DEVICEMESSAGE_H

#include <string>

#include "board/Ring.h"
#include "protocol/DeviceCapabilities.h"

namespace dartomat::common {

// Which kind of message this is.
enum class DeviceMessageType
{
    Hit,
    Capabilities,
    Heartbeat,
    Error,
    // The darts were pulled out of the board -- the player's turn is over.
    Takeout,
    // Something keeps the device from detecting darts, until Ready.
    Problem,
    // No problem (any more).
    Ready,
    // From the app to the device: calibrate the cameras anew and start the
    // detection afresh (the calibrate button in the game).
    Calibrate
};

// A decoded message to/from the physical dart-scoring device. Only the
// field(s) matching getType() are meaningful.
//
// A Hit message carries the raw, not-yet-validated sector/ring the device
// reported -- DartomatProtocol only decodes the wire format, it doesn't
// judge whether a hit is possible. ScoringEngine::validate() is what turns
// this raw data into a trustworthy Dart before it reaches GameEngine.
class DeviceMessage
{
public:
    // distanceMm: how far from the board's centre the dart is, if known
    // (negative: not known). Used to decide a bull-off.
    static DeviceMessage hit(int sector, Ring ring, double distanceMm = -1.0);
    static DeviceMessage capabilities(const DeviceCapabilities &capabilities);
    static DeviceMessage heartbeat();
    static DeviceMessage error(int code, std::string message);
    static DeviceMessage takeout();
    static DeviceMessage problem(int code, std::string message);
    static DeviceMessage ready();
    static DeviceMessage calibrate();

    DeviceMessageType getType() const;

    // Meaningful only when getType() == Hit.
    int getHitSector() const;
    Ring getHitRing() const;
    double getHitDistance() const; // negative: not known

    // Meaningful only when getType() == Capabilities.
    const DeviceCapabilities &getCapabilities() const;

    // Meaningful only when getType() == Error or Problem.
    int getErrorCode() const;
    const std::string &getErrorMessage() const;

private:
    explicit DeviceMessage(DeviceMessageType type);

    DeviceMessageType mType;
    int mHitSector;
    Ring mHitRing;
    double mHitDistance;
    DeviceCapabilities mCapabilities;
    int mErrorCode;
    std::string mErrorMessage;
};

} // namespace dartomat::common

#endif // DARTOMAT_COMMON_PROTOCOL_DEVICEMESSAGE_H
#include "protocol/DeviceMessage.h"

#include <utility>

namespace dartomat::common {

DeviceMessage::DeviceMessage(DeviceMessageType type)
    : mType(type)
    , mHitSector(0)
    , mHitRing(Ring::Miss)
    , mHitDistance(-1.0)
    , mErrorCode(0)
{
}

DeviceMessage DeviceMessage::hit(int sector, Ring ring, double distanceMm)
{
    DeviceMessage message(DeviceMessageType::Hit);
    message.mHitSector = sector;
    message.mHitRing = ring;
    message.mHitDistance = distanceMm >= 0.0 ? distanceMm : -1.0;
    return message;
}

DeviceMessage DeviceMessage::capabilities(const DeviceCapabilities &capabilities)
{
    DeviceMessage message(DeviceMessageType::Capabilities);
    message.mCapabilities = capabilities;
    return message;
}

DeviceMessage DeviceMessage::heartbeat()
{
    return DeviceMessage(DeviceMessageType::Heartbeat);
}

DeviceMessage DeviceMessage::error(int code, std::string message)
{
    DeviceMessage deviceMessage(DeviceMessageType::Error);
    deviceMessage.mErrorCode = code;
    deviceMessage.mErrorMessage = std::move(message);
    return deviceMessage;
}

DeviceMessage DeviceMessage::takeout()
{
    return DeviceMessage(DeviceMessageType::Takeout);
}

DeviceMessage DeviceMessage::problem(int code, std::string message)
{
    DeviceMessage deviceMessage(DeviceMessageType::Problem);
    deviceMessage.mErrorCode = code;
    deviceMessage.mErrorMessage = std::move(message);
    return deviceMessage;
}

DeviceMessage DeviceMessage::ready()
{
    return DeviceMessage(DeviceMessageType::Ready);
}

DeviceMessage DeviceMessage::calibrate()
{
    return DeviceMessage(DeviceMessageType::Calibrate);
}

DeviceMessageType DeviceMessage::getType() const
{
    return mType;
}

int DeviceMessage::getHitSector() const
{
    return mHitSector;
}

Ring DeviceMessage::getHitRing() const
{
    return mHitRing;
}

double DeviceMessage::getHitDistance() const
{
    return mHitDistance;
}

const DeviceCapabilities &DeviceMessage::getCapabilities() const
{
    return mCapabilities;
}

int DeviceMessage::getErrorCode() const
{
    return mErrorCode;
}

const std::string &DeviceMessage::getErrorMessage() const
{
    return mErrorMessage;
}

} // namespace dartomat::common
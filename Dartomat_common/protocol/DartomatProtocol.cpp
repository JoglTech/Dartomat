#include "protocol/DartomatProtocol.h"

#include <iomanip>
#include <locale>
#include <sstream>

namespace dartomat::common {

DartomatProtocol::DartomatProtocol() = default;

std::optional<Ring> DartomatProtocol::parseRing(const std::string &token) const
{
    if (token == "MISS") {
        return Ring::Miss;
    }
    if (token == "SINGLE") {
        return Ring::Single;
    }
    if (token == "DOUBLE") {
        return Ring::Double;
    }
    if (token == "TREBLE") {
        return Ring::Treble;
    }
    if (token == "OUTER_BULL") {
        return Ring::OuterBull;
    }
    if (token == "INNER_BULL") {
        return Ring::InnerBull;
    }
    return std::nullopt;
}

std::string DartomatProtocol::ringToToken(Ring ring) const
{
    switch (ring) {
    case Ring::Miss:
        return "MISS";
    case Ring::Single:
        return "SINGLE";
    case Ring::Double:
        return "DOUBLE";
    case Ring::Treble:
        return "TREBLE";
    case Ring::OuterBull:
        return "OUTER_BULL";
    case Ring::InnerBull:
        return "INNER_BULL";
    }
    return "MISS";
}

std::optional<DeviceMessage> DartomatProtocol::decode(const std::string &line) const
{
    std::istringstream stream(line);
    stream.imbue(std::locale::classic());
    std::string command;
    if (!(stream >> command)) {
        return std::nullopt;
    }

    if (command == "HIT") {
        int sector = 0;
        std::string ringToken;
        if (!(stream >> sector >> ringToken)) {
            return std::nullopt;
        }

        const std::optional<Ring> ring = parseRing(ringToken);
        if (!ring) {
            return std::nullopt;
        }

        // Optional: the distance from the centre in mm (older apps ignore
        // it, older devices don't send it).
        double distance = -1.0;
        if (!(stream >> distance) || distance < 0.0) {
            distance = -1.0;
        }
        return DeviceMessage::hit(sector, *ring, distance);
    }

    if (command == "CAPABILITIES") {
        DeviceCapabilities capabilities;
        std::string supportedRingsToken;
        if (!(stream >> capabilities.deviceId >> capabilities.firmwareVersion
              >> capabilities.protocolVersion >> capabilities.boardModel
              >> capabilities.batteryPercent >> supportedRingsToken)) {
            return std::nullopt;
        }

        std::istringstream ringsStream(supportedRingsToken);
        std::string ringToken;
        while (std::getline(ringsStream, ringToken, ',')) {
            const std::optional<Ring> ring = parseRing(ringToken);
            if (!ring) {
                return std::nullopt;
            }
            capabilities.supportedRings.push_back(*ring);
        }

        return DeviceMessage::capabilities(capabilities);
    }

    if (command == "HEARTBEAT") {
        return DeviceMessage::heartbeat();
    }

    if (command == "TAKEOUT") {
        return DeviceMessage::takeout();
    }

    if (command == "READY") {
        return DeviceMessage::ready();
    }

    if (command == "CALIBRATE") {
        return DeviceMessage::calibrate();
    }

    if (command == "ERROR" || command == "PROBLEM") {
        int code = 0;
        if (!(stream >> code)) {
            return std::nullopt;
        }

        std::string message;
        std::getline(stream, message);
        if (!message.empty() && message.front() == ' ') {
            message.erase(0, 1);
        }

        return command == "ERROR" ? DeviceMessage::error(code, message) : DeviceMessage::problem(code, message);
    }

    return std::nullopt;
}

std::string DartomatProtocol::encode(const DeviceMessage &message) const
{
    switch (message.getType()) {
    case DeviceMessageType::Hit:
    {
        std::string line = "HIT " + std::to_string(message.getHitSector()) + " " + ringToToken(message.getHitRing());
        if (message.getHitDistance() >= 0.0) {
            std::ostringstream distance;
            distance.imbue(std::locale::classic());
            distance << std::fixed << std::setprecision(1) << message.getHitDistance();
            line += " " + distance.str();
        }
        return line;
    }

    case DeviceMessageType::Capabilities: {
        const DeviceCapabilities &capabilities = message.getCapabilities();

        std::string supportedRings;
        bool first = true;
        for (Ring ring : capabilities.supportedRings) {
            if (!first) {
                supportedRings += ",";
            }
            supportedRings += ringToToken(ring);
            first = false;
        }

        return "CAPABILITIES " + capabilities.deviceId + " " + capabilities.firmwareVersion + " "
            + capabilities.protocolVersion + " " + capabilities.boardModel + " "
            + std::to_string(capabilities.batteryPercent) + " " + supportedRings;
    }

    case DeviceMessageType::Heartbeat:
        return "HEARTBEAT";

    case DeviceMessageType::Error:
        return "ERROR " + std::to_string(message.getErrorCode()) + " " + message.getErrorMessage();

    case DeviceMessageType::Takeout:
        return "TAKEOUT";

    case DeviceMessageType::Problem:
        return "PROBLEM " + std::to_string(message.getErrorCode()) + " " + message.getErrorMessage();

    case DeviceMessageType::Ready:
        return "READY";

    case DeviceMessageType::Calibrate:
        return "CALIBRATE";
    }

    return "";
}

} // namespace dartomat::common
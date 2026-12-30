// Unit tests for protocol/ (DartomatProtocol, DeviceMessage). Plain
// executable, registered with CTest -- no external test framework.

#include <cmath>
#include <iostream>
#include <string>

#include "board/Ring.h"
#include "protocol/DartShorthand.h"
#include "protocol/DartomatProtocol.h"
#include "protocol/DeviceCapabilities.h"
#include "protocol/DeviceMessage.h"

using namespace dartomat::common;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

void testDecodeHit()
{
    DartomatProtocol protocol;

    auto message = protocol.decode("HIT 20 TREBLE");
    expect(message.has_value(), "a well-formed HIT line decodes");
    expect(message->getType() == DeviceMessageType::Hit, "decoded message is a Hit");
    expect(message->getHitSector() == 20, "decoded hit sector is 20");
    expect(message->getHitRing() == Ring::Treble, "decoded hit ring is Treble");
    expect(message->getHitDistance() < 0, "without a distance it isn't known");

    auto withDistance = protocol.decode("HIT 25 OUTER_BULL 8.4");
    expect(withDistance && withDistance->getHitRing() == Ring::OuterBull
               && std::abs(withDistance->getHitDistance() - 8.4) < 1e-9,
           "the optional distance from the centre decodes");
    expect(protocol.encode(*withDistance) == "HIT 25 OUTER_BULL 8.4", "and encodes with one decimal");
    expect(protocol.encode(DeviceMessage::hit(20, Ring::Treble)) == "HIT 20 TREBLE", "no distance, nothing added");
    auto garbage = protocol.decode("HIT 20 TREBLE x");
    expect(garbage && garbage->getHitDistance() < 0, "an unreadable distance is just not known");
}

void testDecodeCapabilities()
{
    DartomatProtocol protocol;

    auto message = protocol.decode("CAPABILITIES dartomat-01 1.2.0 1 StandardBoard 87 SINGLE,DOUBLE,TREBLE,OUTER_BULL,INNER_BULL,MISS");
    expect(message.has_value(), "a well-formed CAPABILITIES line decodes");
    expect(message->getType() == DeviceMessageType::Capabilities, "decoded message is Capabilities");

    const DeviceCapabilities &capabilities = message->getCapabilities();
    expect(capabilities.deviceId == "dartomat-01", "device id decodes correctly");
    expect(capabilities.firmwareVersion == "1.2.0", "firmware version decodes correctly");
    expect(capabilities.protocolVersion == "1", "protocol version decodes correctly");
    expect(capabilities.boardModel == "StandardBoard", "board model decodes correctly");
    expect(capabilities.batteryPercent == 87, "battery percent decodes correctly");
    expect(capabilities.supportedRings.size() == 6, "all six supported rings decode");
    expect(capabilities.supportedRings[2] == Ring::Treble, "supported rings decode in order");
}

void testDecodeHeartbeat()
{
    DartomatProtocol protocol;

    auto message = protocol.decode("HEARTBEAT");
    expect(message.has_value(), "a HEARTBEAT line decodes");
    expect(message->getType() == DeviceMessageType::Heartbeat, "decoded message is a Heartbeat");
}

void testDecodeError()
{
    DartomatProtocol protocol;

    auto message = protocol.decode("ERROR 3 Sensor jam detected");
    expect(message.has_value(), "a well-formed ERROR line decodes");
    expect(message->getType() == DeviceMessageType::Error, "decoded message is an Error");
    expect(message->getErrorCode() == 3, "error code decodes correctly");
    expect(message->getErrorMessage() == "Sensor jam detected", "error message text decodes correctly, spaces included");
}

void testDecodeRejectsGarbage()
{
    DartomatProtocol protocol;

    expect(!protocol.decode("").has_value(), "an empty line does not decode");
    expect(!protocol.decode("NOT_A_COMMAND").has_value(), "an unknown command does not decode");
    expect(!protocol.decode("HIT notanumber TREBLE").has_value(), "a non-numeric sector does not decode");
    expect(!protocol.decode("HIT 20 NOT_A_RING").has_value(), "an unknown ring token does not decode");
    expect(!protocol.decode("HIT 20").has_value(), "a HIT line missing its ring does not decode");
    expect(!protocol.decode("ERROR notanumber message").has_value(), "a non-numeric error code does not decode");
}

void testEncodeDecodeRoundTripHit()
{
    DartomatProtocol protocol;

    const DeviceMessage original = DeviceMessage::hit(19, Ring::Double);
    const std::string encoded = protocol.encode(original);
    const auto decoded = protocol.decode(encoded);

    expect(decoded.has_value(), "an encoded Hit message decodes back");
    expect(decoded->getType() == DeviceMessageType::Hit, "round-tripped message is still a Hit");
    expect(decoded->getHitSector() == 19, "round-tripped hit sector matches");
    expect(decoded->getHitRing() == Ring::Double, "round-tripped hit ring matches");
}

void testEncodeDecodeRoundTripCapabilities()
{
    DartomatProtocol protocol;

    DeviceCapabilities capabilities;
    capabilities.deviceId = "dartomat-42";
    capabilities.firmwareVersion = "2.0.1";
    capabilities.protocolVersion = "1";
    capabilities.boardModel = "ProBoard";
    capabilities.batteryPercent = 55;
    capabilities.supportedRings = {Ring::Single, Ring::Double, Ring::Treble};

    const DeviceMessage original = DeviceMessage::capabilities(capabilities);
    const std::string encoded = protocol.encode(original);
    const auto decoded = protocol.decode(encoded);

    expect(decoded.has_value(), "an encoded Capabilities message decodes back");
    expect(decoded->getCapabilities().deviceId == "dartomat-42", "round-tripped device id matches");
    expect(decoded->getCapabilities().batteryPercent == 55, "round-tripped battery percent matches");
    expect(decoded->getCapabilities().supportedRings.size() == 3, "round-tripped supported rings count matches");
}

void testProblem()
{
    DartomatProtocol protocol;
    expect(protocol.encode(DeviceMessage::problem(6, "Too dark")) == "PROBLEM 6 Too dark", "Problem encodes");
    const auto problem = protocol.decode("PROBLEM 6 Too dark");
    expect(problem && problem->getType() == DeviceMessageType::Problem && problem->getErrorCode() == 6
               && problem->getErrorMessage() == "Too dark",
           "Problem decodes");
    expect(!protocol.decode("PROBLEM"), "a problem needs a code");
    const auto ready = protocol.decode(protocol.encode(DeviceMessage::ready()));
    expect(ready && ready->getType() == DeviceMessageType::Ready, "Ready round-trips");
    expect(protocol.encode(DeviceMessage::calibrate()) == "CALIBRATE", "Calibrate encodes");
    const auto calibrate = protocol.decode("CALIBRATE");
    expect(calibrate && calibrate->getType() == DeviceMessageType::Calibrate, "Calibrate decodes");
}

void testTakeout()
{
    DartomatProtocol protocol;

    const auto decoded = protocol.decode("TAKEOUT");
    expect(decoded.has_value(), "TAKEOUT decodes");
    expect(decoded && decoded->getType() == DeviceMessageType::Takeout, "decoded message is a Takeout");

    expect(protocol.encode(DeviceMessage::takeout()) == "TAKEOUT", "Takeout encodes to TAKEOUT");
    const auto roundTripped = protocol.decode(protocol.encode(DeviceMessage::takeout()));
    expect(roundTripped && roundTripped->getType() == DeviceMessageType::Takeout, "Takeout round-trips");
}

void testEncodeDecodeRoundTripHeartbeat()
{
    DartomatProtocol protocol;

    const std::string encoded = protocol.encode(DeviceMessage::heartbeat());
    const auto decoded = protocol.decode(encoded);

    expect(decoded.has_value(), "an encoded Heartbeat message decodes back");
    expect(decoded->getType() == DeviceMessageType::Heartbeat, "round-tripped message is still a Heartbeat");
}

void testEncodeDecodeRoundTripError()
{
    DartomatProtocol protocol;

    const DeviceMessage original = DeviceMessage::error(7, "board disconnected unexpectedly");
    const std::string encoded = protocol.encode(original);
    const auto decoded = protocol.decode(encoded);

    expect(decoded.has_value(), "an encoded Error message decodes back");
    expect(decoded->getErrorCode() == 7, "round-tripped error code matches");
    expect(decoded->getErrorMessage() == "board disconnected unexpectedly", "round-tripped error message matches");
}

void testShorthand()
{
    const DartomatProtocol protocol;
    const auto toLine = [&protocol](const std::string &text) {
        const auto message = parseDartShorthand(text);
        return message ? protocol.encode(*message) : std::string("-");
    };
    expect(toLine("t20") == "HIT 20 TREBLE" && toLine("D16") == "HIT 16 DOUBLE" && toLine("s5") == "HIT 5 SINGLE",
           "ring letter and sector");
    expect(toLine("bull") == "HIT 25 OUTER_BULL" && toLine("50") == "HIT 25 INNER_BULL", "bulls");
    expect(toLine("miss") == "HIT 0 MISS" && toLine("takeout") == "TAKEOUT", "miss and takeout");
    for (const char *invalid : { "", "t", "t0", "t21", "x20", "20", "t20x", "t99999999999" }) {
        expect(toLine(invalid) == "-", std::string("rejected: \"") + invalid + "\"");
    }
}

} // namespace

int main()
{
    testDecodeHit();
    testDecodeCapabilities();
    testDecodeHeartbeat();
    testDecodeError();
    testDecodeRejectsGarbage();
    testEncodeDecodeRoundTripHit();
    testEncodeDecodeRoundTripCapabilities();
    testEncodeDecodeRoundTripHeartbeat();
    testTakeout();
    testProblem();
    testEncodeDecodeRoundTripError();
    testShorthand();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }

    std::cout << "All tests passed.\n";
    return 0;
}
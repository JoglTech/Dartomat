// dartomat-ble-check -- Phase 0 check of the BLE link (Dartomat_detection/
// PROJECT_PLAN.md). Advertises like a Dartomat board; the app finds it,
// connects, and receives whatever is typed here:
//
//   t20  d16  s5        treble 20, double 16, single 5
//   25 / bull           outer bull         50 / bullseye   inner bull
//   miss                a miss              takeout         darts pulled
//   HIT 20 TREBLE ...   any raw protocol line
//   help / quit
//
// Usage: dartomat-ble-check [advertised name]   (default "Dartomat Board")

#include <cctype>
#include <iostream>
#include <optional>
#include <string>
#include <thread>

#include <QCoreApplication>
#include <QTimer>

#include "BlePeripheral.h"
#include "protocol/DartomatProtocol.h"
#include "protocol/DeviceCapabilities.h"
#include "protocol/DeviceMessage.h"

using namespace dartomat;

namespace {

constexpr int kHeartbeatIntervalMs = 5000;

void printHelp()
{
    std::cout << "Commands: t20 d16 s5 | 25 bull | 50 bullseye | miss | takeout | <raw protocol line> | help | quit\n";
}

std::string toLower(std::string text)
{
    for (char &c : text) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return text;
}

// Turns a typed shortcut or raw protocol line into a message to send.
std::optional<common::DeviceMessage> parseCommand(const std::string &input, const common::DartomatProtocol &protocol)
{
    const std::string lower = toLower(input);
    if (lower == "takeout") {
        return common::DeviceMessage::takeout();
    }
    if (lower == "miss") {
        return common::DeviceMessage::hit(0, common::Ring::Miss);
    }
    if (lower == "25" || lower == "bull") {
        return common::DeviceMessage::hit(25, common::Ring::OuterBull);
    }
    if (lower == "50" || lower == "bullseye") {
        return common::DeviceMessage::hit(25, common::Ring::InnerBull);
    }
    if (lower.size() >= 2 && (lower[0] == 's' || lower[0] == 'd' || lower[0] == 't')
        && lower.find_first_not_of("0123456789", 1) == std::string::npos) {
        const int sector = std::stoi(lower.substr(1));
        if (sector < 1 || sector > 20) {
            return std::nullopt;
        }
        const common::Ring ring = lower[0] == 's' ? common::Ring::Single
                                  : lower[0] == 'd' ? common::Ring::Double
                                                    : common::Ring::Treble;
        return common::DeviceMessage::hit(sector, ring);
    }
    return protocol.decode(input);
}

common::DeviceCapabilities makeCapabilities()
{
    common::DeviceCapabilities capabilities;
    capabilities.deviceId = "BLE-CHECK";
    capabilities.firmwareVersion = "ble-check-0.1";
    capabilities.protocolVersion = "1";
    capabilities.boardModel = "Dartomat-BLE-Check"; // no spaces: fields are space-separated
    capabilities.batteryPercent = 100;
    capabilities.supportedRings = { common::Ring::Miss, common::Ring::Single, common::Ring::Double,
                                    common::Ring::Treble, common::Ring::OuterBull, common::Ring::InnerBull };
    return capabilities;
}

} // namespace

int main(int argc, char *argv[])
{
#ifdef Q_OS_LINUX
    // Use BlueZ's D-Bus peripheral API (no root/CAP_NET_ADMIN needed). It's
    // the default in recent Qt; this makes older 6.5/6.6 builds use it too.
    qputenv("QT_BLUETOOTH_USE_DBUS_PERIPHERAL", "1");
#endif

    QCoreApplication app(argc, argv);
    const QString name = argc > 1 ? QString::fromLocal8Bit(argv[1]) : QStringLiteral("Dartomat Board");

    common::DartomatProtocol protocol;
    detection::BlePeripheral peripheral(name);

    auto send = [&](const common::DeviceMessage &message) {
        const std::string line = protocol.encode(message);
        if (peripheral.sendLine(line)) {
            std::cout << "-> " << line << std::endl;
        } else {
            std::cout << "(not sent, no app connected) " << line << std::endl;
        }
    };

    QObject::connect(&peripheral, &detection::BlePeripheral::advertisingStarted, [&] {
        std::cout << "Advertising as \"" << name.toStdString() << "\" -- open the app and scan." << std::endl;
    });
    QObject::connect(&peripheral, &detection::BlePeripheral::clientConnected, [] {
        std::cout << "App connected." << std::endl;
    });
    QObject::connect(&peripheral, &detection::BlePeripheral::clientSubscribed, [&] {
        std::cout << "Notifications on, sending handshake." << std::endl;
        send(common::DeviceMessage::capabilities(makeCapabilities()));
    });
    QObject::connect(&peripheral, &detection::BlePeripheral::clientDisconnected, [] {
        std::cout << "App disconnected." << std::endl;
    });
    QObject::connect(&peripheral, &detection::BlePeripheral::lineReceived, [](const QString &line) {
        std::cout << "<- " << line.toStdString() << std::endl;
    });
    QObject::connect(&peripheral, &detection::BlePeripheral::errorOccurred, [](const QString &message) {
        std::cerr << "Error: " << message.toStdString() << std::endl;
    });

    QTimer heartbeat;
    heartbeat.setInterval(kHeartbeatIntervalMs);
    QObject::connect(&heartbeat, &QTimer::timeout, [&] {
        if (peripheral.isClientSubscribed()) {
            peripheral.sendLine(protocol.encode(common::DeviceMessage::heartbeat()));
        }
    });
    heartbeat.start();

    auto handleInput = [&](const std::string &input) {
        if (input.empty()) {
            return;
        }
        const std::string lower = toLower(input);
        if (lower == "quit" || lower == "exit") {
            QCoreApplication::quit();
            return;
        }
        if (lower == "help") {
            printHelp();
            return;
        }
        if (const auto message = parseCommand(input, protocol)) {
            send(*message);
        } else {
            std::cout << "Unknown command \"" << input << "\". ";
            printHelp();
        }
    };

    // Console input is read on a plain thread (portable, unlike watching
    // stdin's file descriptor) and handed to the Qt event loop line by line.
    std::thread([&app, handleInput] {
        std::string line;
        while (std::getline(std::cin, line)) {
            QMetaObject::invokeMethod(&app, [handleInput, line] { handleInput(line); }, Qt::QueuedConnection);
        }
    }).detach();

    printHelp();
    peripheral.start();
    return app.exec();
}

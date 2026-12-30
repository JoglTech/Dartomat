// Unit tests for bluetooth/AppLink, with a stand-in for Bluetooth itself.

#include <algorithm>
#include <string>
#include <thread>
#include <vector>

#include <QCoreApplication>
#include <QElapsedTimer>

#include "bluetooth/AppLink.h"
#include "tests/TestSupport.h"

using namespace dartomat;
using namespace dartomat::detection;

namespace {

class FakePeripheral : public LinePeripheral
{
public:
    void start() override { emit advertisingStarted(); }
    bool isClientSubscribed() const override { return mSubscribed; }
    bool sendLine(const std::string &line) override
    {
        if (mSubscribed) {
            mLines.push_back(line);
        }
        return mSubscribed;
    }

    // Like the real app: turns on notifications, then greets.
    void connectApp()
    {
        emit clientConnected();
        mSubscribed = true;
        emit clientSubscribed();
        emit lineReceived(QStringLiteral("HEARTBEAT"));
    }
    void disconnectApp()
    {
        mSubscribed = false;
        emit clientDisconnected();
    }
    // What arrived since the last call.
    std::vector<std::string> takeLines() { return std::exchange(mLines, {}); }

private:
    bool mSubscribed = false;
    std::vector<std::string> mLines;
};

struct Link
{
    explicit Link(int heartbeatIntervalMs = 60000, int reminderIntervalMs = 60000)
        : logger(LogLevel::Error, false)
        , link(std::unique_ptr<LinePeripheral>(peripheral), makeCapabilities(), logger, heartbeatIntervalMs,
               reminderIntervalMs)
    {
    }

    static common::DeviceCapabilities makeCapabilities()
    {
        common::DeviceCapabilities capabilities;
        capabilities.deviceId = "TEST";
        capabilities.firmwareVersion = "1.0";
        capabilities.protocolVersion = "1";
        capabilities.boardModel = "Model";
        capabilities.batteryPercent = 100;
        capabilities.supportedRings = { common::Ring::Single };
        return capabilities;
    }

    FakePeripheral *peripheral = new FakePeripheral; // owned by the link
    Logger logger;
    AppLink link;
};

void processEvents(int milliseconds = 0)
{
    QElapsedTimer timer;
    timer.start();
    do {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    } while (!timer.hasExpired(milliseconds));
}

void testGreeting()
{
    Link link;
    link.link.setProblemSource([] { return common::DeviceMessage::problem(2, "Camera cam1 is gone"); });
    link.link.start();
    link.peripheral->connectApp();
    const std::vector<std::string> greeting { "CAPABILITIES TEST 1.0 1 Model 100 SINGLE",
                                               "PROBLEM 2 Camera cam1 is gone" };
    expect(link.peripheral->takeLines() == greeting, "introduces the board once and tells what is wrong");
    link.peripheral->disconnectApp();
    link.peripheral->connectApp();
    expect(link.peripheral->takeLines() == greeting, "the next app is greeted, too");
}

void testMessages()
{
    Link link;
    link.link.start();
    link.link.sendMessage(common::DeviceMessage::hit(20, common::Ring::Treble));
    processEvents();
    link.peripheral->connectApp();
    link.peripheral->takeLines();
    processEvents();
    expect(link.peripheral->takeLines().empty(), "darts from before the connection aren't sent later");

    // The detection has its own threads.
    std::thread([&link] {
        link.link.sendMessage(common::DeviceMessage::hit(16, common::Ring::Double));
        link.link.sendMessage(common::DeviceMessage::takeout());
    }).join();
    expect(link.peripheral->takeLines().empty(), "nothing is sent on a foreign thread");
    processEvents();
    expect(link.peripheral->takeLines() == std::vector<std::string> { "HIT 16 DOUBLE", "TAKEOUT" }, "but in order");
}

void testHeartbeat()
{
    Link link(20);
    link.link.start();
    link.peripheral->connectApp();
    link.peripheral->takeLines();
    processEvents(300);
    const auto lines = link.peripheral->takeLines();
    expect(lines.size() >= 3 && std::count(lines.begin(), lines.end(), "HEARTBEAT") == std::ssize(lines),
           "sends heartbeats");
}

void testReminder()
{
    Link link(60000, 20);
    bool dark = true;
    link.link.setProblemSource([&dark] {
        return dark ? std::optional(common::DeviceMessage::problem(6, "Too dark")) : std::nullopt;
    });
    link.link.start();
    link.peripheral->connectApp();
    link.peripheral->takeLines();
    processEvents(300);
    expect(link.peripheral->takeLines().size() >= 3, "reminds of a problem");
    dark = false;
    processEvents(100);
    expect(link.peripheral->takeLines().empty(), "until it is solved");
}

void testUnnoticedReconnect()
{
    Link link;
    link.link.start();
    link.peripheral->connectApp();
    link.peripheral->takeLines();
    std::this_thread::sleep_for(std::chrono::milliseconds(3100));
    emit link.peripheral->lineReceived(QStringLiteral("HEARTBEAT"));
    expect(link.peripheral->takeLines().size() == 1, "an app that starts over is greeted again");
}

void testCalibrateCommand()
{
    Link link;
    int calibrations = 0;
    link.link.setCommandHandler([&calibrations](const common::DeviceMessage &command) {
        calibrations += command.getType() == common::DeviceMessageType::Calibrate ? 1 : 0;
    });
    link.link.start();
    link.peripheral->connectApp();
    emit link.peripheral->lineReceived(QStringLiteral("HEARTBEAT"));
    expect(calibrations == 0, "a heartbeat is no command");
    emit link.peripheral->lineReceived(QStringLiteral("CALIBRATE"));
    expect(calibrations == 1, "the app's calibrate button reaches the detection");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    testGreeting();
    testMessages();
    testHeartbeat();
    testReminder();
    testUnnoticedReconnect();
    testCalibrateCommand();
    return reportResult();
}

// Unit tests for device/DeviceManager, driven by the SimulatedBoard
// transport (no Bluetooth hardware or permissions involved): scanning,
// connecting, line reassembly from chunked data, message dispatch, and
// the reconnect-on-drop policy. Plain executable, registered with CTest.

#include <QCoreApplication>
#include <iostream>
#include <string>
#include <vector>

#include "device/DeviceManager.h"
#include "device/SimulatedBoard.h"
#include "tests/TestWait.h"

using namespace dartomat;
using device::DeviceConnectionState;
using device::DeviceManager;
using device::SimulatedBoard;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

struct Hit
{
    int sector;
    core::Ring ring;
};

// A DeviceManager with only the simulator, plus everything it emitted.
struct Fixture
{
    SimulatedBoard *board = new SimulatedBoard;
    DeviceManager manager { { board } };

    std::vector<QBluetoothDeviceInfo> found;
    bool scanDone = false;
    std::vector<DeviceConnectionState> states;
    std::vector<Hit> hits;
    int takeouts = 0;
    int capabilities = 0;
    std::vector<int> errorCodes;

    Fixture()
    {
        QObject::connect(&manager, &DeviceManager::deviceFound, [this](const QBluetoothDeviceInfo &d) { found.push_back(d); });
        QObject::connect(&manager, &DeviceManager::scanFinished, [this] { scanDone = true; });
        QObject::connect(&manager, &DeviceManager::connectionStateChanged, [this](DeviceConnectionState s) { states.push_back(s); });
        QObject::connect(&manager, &DeviceManager::hitReceived, [this](int s, core::Ring r) { hits.push_back({ s, r }); });
        QObject::connect(&manager, &DeviceManager::takeoutReceived, [this] { ++takeouts; });
        QObject::connect(&manager, &DeviceManager::capabilitiesReceived, [this](const common::DeviceCapabilities &) { ++capabilities; });
        QObject::connect(&manager, &DeviceManager::deviceErrorReceived, [this](int code, const QString &) { errorCodes.push_back(code); });
    }

    bool connect()
    {
        board->setEnabled(true);
        manager.startScan();
        if (!waitFor([this] { return scanDone; }) || found.empty()) {
            return false;
        }
        manager.connectToDevice(found.front());
        return waitFor([this] { return manager.getConnectionState() == DeviceConnectionState::Connected; });
    }
};

// Connects instantly and records what the app sends.
class RecordingTransport : public device::DeviceTransport
{
public:
    void startScan() override {}
    void stopScan() override {}
    void connectToDevice(const QBluetoothDeviceInfo &) override { mConnected = true; emit connected(); }
    void disconnectFromDevice() override { mConnected = false; emit disconnected(); }
    bool isConnected() const override { return mConnected; }
    bool sendData(const QByteArray &data) override { sent += data; return mConnected; }

    QByteArray sent;

private:
    bool mConnected = false;
};

void testGreetsBoardOnEveryConnect()
{
    auto *transport = new RecordingTransport;
    DeviceManager manager { { transport } };
    manager.connectToDevice(QBluetoothDeviceInfo());
    expect(transport->sent == "HEARTBEAT\n", "app sends a heartbeat right after connecting");
    manager.disconnectFromDevice();
    manager.connectToDevice(QBluetoothDeviceInfo());
    expect(transport->sent == "HEARTBEAT\nHEARTBEAT\n", "app greets again after reconnecting");
}

void testScanFindsSimulatorOnlyWhenEnabled()
{
    Fixture f;
    f.manager.startScan();
    expect(waitFor([&] { return f.scanDone; }), "scan finishes");
    expect(f.found.empty(), "a disabled simulator isn't found");

    Fixture g;
    g.board->setEnabled(true);
    g.manager.startScan();
    expect(waitFor([&] { return g.scanDone; }), "scan finishes when enabled");
    expect(g.found.size() == 1 && SimulatedBoard::isSimulator(g.found.front()), "the enabled simulator is found");
}

void testConnectAndHandshake()
{
    Fixture f;
    expect(f.connect(), "connecting to the simulator succeeds");
    expect(f.states.size() >= 2 && f.states[0] == DeviceConnectionState::Connecting
               && f.states.back() == DeviceConnectionState::Connected,
           "state goes Connecting -> Connected");
    // The CAPABILITIES line is ~70 bytes, i.e. split into 4 chunks.
    expect(waitFor([&] { return f.capabilities == 1; }), "the chunked capabilities handshake is reassembled and decoded");
}

void testMessagesAreDispatched()
{
    Fixture f;
    f.connect();

    f.board->simulateHit(20, core::Ring::Treble);
    f.board->simulateHit(25, core::Ring::InnerBull);
    f.board->simulateTakeout();
    f.board->simulateError(7, "sensor fault");

    expect(f.hits.size() == 2, "both hits arrive");
    if (f.hits.size() == 2) {
        expect(f.hits[0].sector == 20 && f.hits[0].ring == core::Ring::Treble, "first hit is T20");
        expect(f.hits[1].sector == 25 && f.hits[1].ring == core::Ring::InnerBull, "second hit is the bull");
    }
    expect(f.takeouts == 1, "takeout arrives");

    QString problem;
    QObject::connect(&f.manager, &DeviceManager::deviceProblemReceived,
                     [&problem](int code, const QString &message) { problem = QString::number(code) + message; });
    QObject::connect(&f.manager, &DeviceManager::deviceReady, [&problem] { problem = "ready"; });
    f.board->simulateProblem(6, "Too dark to see the board");
    expect(problem == "6Too dark to see the board", "a lasting problem arrives");
    f.board->simulateReady();
    expect(problem == "ready", "and its end");
    expect(f.errorCodes.size() == 1 && f.errorCodes[0] == 7, "device error arrives with its code");
}

void testLineReassembly()
{
    Fixture f;
    f.connect();

    f.board->sendRaw("HI");
    f.board->sendRaw("T 5 DOU");
    expect(f.hits.empty(), "a partial line isn't decoded yet");
    f.board->sendRaw("BLE\r\nHIT 1 SINGLE\nGARBAGE LINE\n\nHIT 2 TREBLE\n");
    expect(f.hits.size() == 3, "split line, CRLF, multiple lines per chunk all decode; garbage and blank lines are dropped");
    if (f.hits.size() == 3) {
        expect(f.hits[0].sector == 5 && f.hits[0].ring == core::Ring::Double, "the split line decodes to D5");
        expect(f.hits[2].sector == 2 && f.hits[2].ring == core::Ring::Treble, "the last line decodes to T2");
    }
}

void testPartialLineDroppedOnReconnect()
{
    Fixture f;
    f.connect();

    f.board->sendRaw("HIT 20 TRE"); // the link drops mid-line
    f.board->simulateConnectionLoss();
    expect(waitFor([&] { return f.manager.getConnectionState() == DeviceConnectionState::Connected; },
                   DeviceManager::kReconnectIntervalMs + 2000),
           "auto-reconnect after a drop");
    f.board->sendRaw("HIT 3 SINGLE\n");
    expect(f.hits.size() == 1 && f.hits[0].sector == 3, "the stale half line isn't glued to new data");
}

void testReconnectWaitsUntilReachable()
{
    Fixture f;
    f.connect();
    f.states.clear();

    // Out of range for longer than one reconnect interval: the first
    // attempt fails, a later one succeeds.
    f.board->simulateConnectionLoss(DeviceManager::kReconnectIntervalMs + 500);
    expect(f.manager.getConnectionState() == DeviceConnectionState::Disconnected, "a drop is reported as Disconnected");
    expect(waitFor([&] { return f.manager.getConnectionState() == DeviceConnectionState::Connected; },
                   3 * DeviceManager::kReconnectIntervalMs + 2000),
           "reconnects once the board is reachable again");

    int connectingCount = 0;
    for (auto state : f.states) {
        if (state == DeviceConnectionState::Connecting) {
            ++connectingCount;
        }
    }
    expect(connectingCount >= 2, "it took more than one attempt");
}

void testExplicitDisconnectDoesNotReconnect()
{
    Fixture f;
    f.connect();
    f.manager.disconnectFromDevice();
    expect(f.manager.getConnectionState() == DeviceConnectionState::Disconnected, "disconnect is immediate");
    waitFor([] { return false; }, DeviceManager::kReconnectIntervalMs + 500);
    expect(f.manager.getConnectionState() == DeviceConnectionState::Disconnected, "no reconnect after an explicit disconnect");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testGreetsBoardOnEveryConnect();
    testScanFindsSimulatorOnlyWhenEnabled();
    testConnectAndHandshake();
    testMessagesAreDispatched();
    testLineReassembly();
    testPartialLineDroppedOnReconnect();
    testReconnectWaitsUntilReachable();
    testExplicitDisconnectDoesNotReconnect();

    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}

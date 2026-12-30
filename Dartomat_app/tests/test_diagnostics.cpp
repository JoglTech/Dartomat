// Unit tests for app/controllers/DiagnosticsController: what goes into the
// diagnostics ZIP (the detection's logs and pictures, info.txt, not the
// database) and that it is written in the background.
// Plain executable, registered with CTest -- no external test framework.

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <cstdint>
#include <iostream>
#include <map>
#include <string>

#include "app/controllers/DiagnosticsController.h"

using dartomat::app::DiagnosticsController;

namespace {

int gFailures = 0;

void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

void writeFile(const QString &path, const QByteArray &bytes)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        expect(false, "test file " + path.toStdString());
        return;
    }
    file.write(bytes);
}

std::uint32_t get16(const QByteArray &bytes, qsizetype at)
{
    return static_cast<unsigned char>(bytes[at]) | (static_cast<unsigned char>(bytes[at + 1]) << 8);
}

std::uint32_t get32(const QByteArray &bytes, qsizetype at)
{
    return get16(bytes, at) | (get16(bytes, at + 2) << 16);
}

// name -> contents, through the ZIP's table of contents (stored files).
std::map<QString, QByteArray> readZip(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray zip = file.readAll();
    std::map<QString, QByteArray> files;
    if (zip.size() < 22 || get32(zip, zip.size() - 22) != 0x06054b50) {
        return files;
    }
    const qsizetype end = zip.size() - 22;
    qsizetype at = get32(zip, end + 16);
    for (std::uint32_t i = 0, count = get16(zip, end + 10); i < count; ++i) {
        const std::uint32_t size = get32(zip, at + 24);
        const std::uint32_t nameLength = get16(zip, at + 28);
        const std::uint32_t local = get32(zip, at + 42);
        const QString name = QString::fromUtf8(zip.mid(at + 46, nameLength));
        files[name] = zip.mid(local + 30 + get16(zip, local + 26) + get16(zip, local + 28), size);
        at += 46 + nameLength + get16(zip, at + 30) + get16(zip, at + 32);
    }
    return files;
}

void testExport()
{
    QTemporaryDir data;
    QTemporaryDir out;
    writeFile(data.filePath("detection.log"), "2026-12-30 20:15:01 Dart isn't recognized\n");
    writeFile(data.filePath("detection.log.1"), "older lines\n");
    writeFile(data.filePath("unclear/2026-12-30_20-15-01/camera1.jpg"), QByteArray(5000, 'j'));
    writeFile(data.filePath("unclear/2026-12-30_20-15-01/description.txt"), "looks like a dart in 1 camera(s) only");
    writeFile(data.filePath("unclear/2026-12-30_21-00-00/camera2.jpg"), "jpeg");
    writeFile(data.filePath("dartomat.sqlite"), "players and games");

    DiagnosticsController controller(data.path());
    controller.setExportFolder(out.path());
    controller.setInfoProvider([] { return QStringLiteral("App: 0.1.0\n"); });
    expect(controller.getUnclearCount() == 2, "both unclear darts are counted");
    expect(controller.hasDetectionLog(), "the log is seen");

    QSignalSpy finished(&controller, &DiagnosticsController::exportFinished);
    QSignalSpy failed(&controller, &DiagnosticsController::exportFailed);
    expect(controller.exportDiagnostics(), "the export starts");
    expect(controller.isBusy(), "it runs in the background");
    expect(!controller.exportDiagnostics(), "a second export waits for the first");
    expect(finished.wait(10000), "the export finishes");
    expect(failed.isEmpty(), "without a failure");
    expect(!controller.isBusy(), "and isn't busy any more");

    const QString path = controller.getLastExport();
    expect(finished.size() == 1 && finished[0][0].toString() == path, "the path is reported");
    expect(QFileInfo(path).dir() == QDir(out.path()) && path.endsWith(".zip"), "the ZIP is in the export folder");
    expect(QDir(out.path()).entryList(QDir::Files) == QStringList { QFileInfo(path).fileName() },
           "only the ZIP is left there");
    expect(controller.getLastExportFolder() == QUrl::fromLocalFile(QFileInfo(path).absolutePath()),
           "its folder can be opened");

    const auto files = readZip(path);
    const QString root = QFileInfo(path).completeBaseName() + "/";
    expect(files.size() == 6, "logs, pictures and info.txt are in it: " + std::to_string(files.size()));
    expect(files.count(root + "detection.log") && files.count(root + "detection.log.1"), "both logs");
    expect(files.count(root + "unclear/2026-12-30_20-15-01/camera1.jpg")
               && files.at(root + "unclear/2026-12-30_20-15-01/camera1.jpg") == QByteArray(5000, 'j'),
           "a picture, unchanged");
    expect(files.count(root + "unclear/2026-12-30_20-15-01/description.txt")
               && files.count(root + "unclear/2026-12-30_21-00-00/camera2.jpg"),
           "every case of the unclear darts");
    for (const auto &[name, bytes] : files) {
        expect(!name.contains("sqlite"), "the database stays out");
    }
    const QString info = QString::fromUtf8(files.count(root + "info.txt") ? files.at(root + "info.txt") : QByteArray());
    expect(info.contains("App: 0.1.0") && info.contains("Unclear darts: 2") && info.contains("Files: 5"),
           "info.txt describes it: " + info.toStdString());
}

void testNothingToExport()
{
    QTemporaryDir data;
    QTemporaryDir out;
    DiagnosticsController controller(data.path());
    controller.setExportFolder(out.path());
    expect(controller.getUnclearCount() == 0 && !controller.hasDetectionLog(), "nothing there");

    QSignalSpy finished(&controller, &DiagnosticsController::exportFinished);
    expect(controller.exportDiagnostics(), "an export still works (the info alone helps)");
    expect(finished.wait(10000), "and finishes");
    const auto files = readZip(controller.getLastExport());
    expect(files.size() == 1, "with just info.txt");
    const QString info = files.empty() ? QString() : QString::fromUtf8(files.begin()->second);
    expect(info.contains("the cameras didn't run on this computer"), "which says why");

    // New pictures show after refresh().
    QSignalSpy changed(&controller, &DiagnosticsController::dataChanged);
    writeFile(data.filePath("unclear/2026-12-30_22-00-00/camera1.jpg"), "jpeg");
    controller.refresh();
    expect(controller.getUnclearCount() == 1 && changed.size() == 1, "refresh() sees a new unclear dart");
}

void testUnwritableFolder()
{
    QTemporaryDir data;
    QTemporaryDir out;
    writeFile(out.filePath("blocked"), "a file, not a folder");
    DiagnosticsController controller(data.path());
    controller.setExportFolder(out.filePath("blocked"));
    QSignalSpy failed(&controller, &DiagnosticsController::exportFailed);
    expect(!controller.exportDiagnostics(), "no folder to write in");
    expect(failed.size() == 1, "the failure is reported");
}

void testDestroyedWhileExporting()
{
    QTemporaryDir data;
    QTemporaryDir out;
    for (int i = 0; i < 20; ++i) {
        writeFile(data.filePath(QStringLiteral("unclear/case%1/camera1.jpg").arg(i)), QByteArray(200000, 'x'));
    }
    {
        DiagnosticsController controller(data.path());
        controller.setExportFolder(out.path());
        controller.exportDiagnostics();
    } // waits for the background thread
    expect(true, "closing the app during an export doesn't crash");
}

} // namespace

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);

    testExport();
    testNothingToExport();
    testUnwritableFolder();
    testDestroyedWhileExporting();

    if (gFailures == 0) {
        std::cout << "All diagnostics tests passed\n";
        return 0;
    }
    std::cerr << gFailures << " failure(s)\n";
    return 1;
}

#include "DiagnosticsController.h"

#include <algorithm>
#include <memory>
#include <system_error>
#include <vector>

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QQmlEngine>
#include <QStandardPaths>
#include <QThread>

#include "core/util/ZipWriter.h"

namespace dartomat::app {

DiagnosticsController *DiagnosticsController::sInstance = nullptr;

namespace {

const char *const kLogName = "detection.log";
const char *const kUnclearFolder = "unclear";

// The detection's log and its older parts (detection.log.1, ...).
std::vector<std::filesystem::path> findLogs(const std::filesystem::path &folder)
{
    std::vector<std::filesystem::path> logs;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        const std::string name = it->path().filename().string();
        if (it->is_regular_file(error) && name.rfind(kLogName, 0) == 0) {
            logs.push_back(it->path());
        }
    }
    std::sort(logs.begin(), logs.end());
    return logs;
}

// Every file in the folder of unclear darts, below it, in order.
std::vector<std::filesystem::path> findUnclearFiles(const std::filesystem::path &folder)
{
    std::vector<std::filesystem::path> files;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator it(folder, error), end; !error && it != end;
         it.increment(error)) {
        if (it->is_regular_file(error)) {
            files.push_back(it->path());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

int countUnclearCases(const std::filesystem::path &folder)
{
    int count = 0;
    std::error_code error;
    for (std::filesystem::directory_iterator it(folder, error), end; !error && it != end; it.increment(error)) {
        if (it->is_directory(error)) {
            ++count;
        }
    }
    return count;
}

bool readFile(const std::filesystem::path &path, QByteArray &bytes)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    bytes = file.readAll();
    return file.error() == QFileDevice::NoError;
}

std::string zipName(const QString &root, const std::filesystem::path &relative)
{
    return (root + QLatin1Char('/') + QString::fromStdU16String(relative.generic_u16string())).toStdString();
}

struct ExportResult
{
    bool ok = false;
    QString path;
    QString message;
};

// Runs in the background thread.
ExportResult writeZip(const QString &dataFolder, const QString &zipPath, const QString &root, QString info)
{
    ExportResult result;
    const std::filesystem::path data = QDir(dataFolder).filesystemAbsolutePath();
    const QString partPath = zipPath + QStringLiteral(".part");

    core::ZipWriter zip;
    if (!zip.open(QFileInfo(partPath).filesystemAbsoluteFilePath())) {
        result.message = QStringLiteral("Can't write %1").arg(QDir::toNativeSeparators(partPath));
        return result;
    }

    // Files can go while this runs: the detection only keeps the newest
    // pictures. Those are left out and counted.
    int added = 0;
    int missing = 0;
    QByteArray bytes;
    bool ok = true;
    if (!dataFolder.isEmpty()) {
        for (const auto &log : findLogs(data)) {
            if (!readFile(log, bytes)) {
                ++missing;
                continue;
            }
            ok = ok && zip.add(zipName(root, log.filename()), std::string_view(bytes.constData(), bytes.size()));
            ++added;
        }
        for (const auto &file : findUnclearFiles(data / kUnclearFolder)) {
            if (!readFile(file, bytes)) {
                ++missing;
                continue;
            }
            ok = ok
                && zip.add(zipName(root, file.lexically_relative(data)),
                           std::string_view(bytes.constData(), bytes.size()));
            ++added;
        }
    }

    info += QStringLiteral("\nFiles: %1").arg(added);
    if (missing > 0) {
        info += QStringLiteral(" (%1 left out: gone while packing)").arg(missing);
    }
    info += QLatin1Char('\n');
    const QByteArray infoBytes = info.toUtf8();
    ok = ok && zip.add(zipName(root, "info.txt"), std::string_view(infoBytes.constData(), infoBytes.size()));
    ok = zip.close() && ok;

    if (!ok) {
        QFile::remove(partPath);
        result.message = QStringLiteral("Writing %1 failed (is the disk full?)").arg(QDir::toNativeSeparators(zipPath));
        return result;
    }
    QFile::remove(zipPath);
    if (!QFile::rename(partPath, zipPath)) {
        QFile::remove(partPath);
        result.message = QStringLiteral("Can't write %1").arg(QDir::toNativeSeparators(zipPath));
        return result;
    }
    result.ok = true;
    result.path = zipPath;
    return result;
}

} // namespace

DiagnosticsController::DiagnosticsController(const QString &dataFolder, QObject *parent)
    : QObject(parent)
    , mDataFolder(dataFolder)
{
    refresh();
}

DiagnosticsController::~DiagnosticsController()
{
    if (mThread) {
        mThread->wait();
        delete mThread.data();
    }
    if (sInstance == this) {
        sInstance = nullptr;
    }
}

void DiagnosticsController::setInstance(DiagnosticsController *instance)
{
    sInstance = instance;
}

DiagnosticsController *DiagnosticsController::create(QQmlEngine *, QJSEngine *)
{
    Q_ASSERT(sInstance);
    QJSEngine::setObjectOwnership(sInstance, QJSEngine::CppOwnership);
    return sInstance;
}

void DiagnosticsController::setInfoProvider(std::function<QString()> provider)
{
    mInfoProvider = std::move(provider);
}

void DiagnosticsController::setExportFolder(const QString &folder)
{
    mExportFolder = folder;
}

bool DiagnosticsController::isBusy() const
{
    return !mThread.isNull();
}

int DiagnosticsController::getUnclearCount() const
{
    return mUnclearCount;
}

bool DiagnosticsController::hasDetectionLog() const
{
    return mHasDetectionLog;
}

QString DiagnosticsController::getLastExport() const
{
    return mLastExport;
}

QUrl DiagnosticsController::getLastExportFolder() const
{
    return mLastExport.isEmpty() ? QUrl() : QUrl::fromLocalFile(QFileInfo(mLastExport).absolutePath());
}

void DiagnosticsController::refresh()
{
    int unclear = 0;
    bool hasLog = false;
    if (!mDataFolder.isEmpty()) {
        const std::filesystem::path data = QDir(mDataFolder).filesystemAbsolutePath();
        unclear = countUnclearCases(data / kUnclearFolder);
        hasLog = !findLogs(data).empty();
    }
    if (unclear != mUnclearCount || hasLog != mHasDetectionLog) {
        mUnclearCount = unclear;
        mHasDetectionLog = hasLog;
        emit dataChanged();
    }
}

QString DiagnosticsController::exportFolder() const
{
    if (!mExportFolder.isEmpty()) {
        return mExportFolder;
    }
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    return downloads.isEmpty() ? mDataFolder : downloads;
}

bool DiagnosticsController::exportDiagnostics()
{
    if (mThread) {
        return false;
    }
    refresh();

    const QString folder = exportFolder();
    if (folder.isEmpty() || !QDir().mkpath(folder)) {
        emit exportFailed(QStringLiteral("There is no folder to save the file in"));
        return false;
    }
    const QDateTime now = QDateTime::currentDateTime();
    const QString root = QStringLiteral("Dartomat-diagnostics-") + now.toString(QStringLiteral("yyyy-MM-dd_HH-mm-ss"));
    const QString zipPath = QDir(folder).absoluteFilePath(root + QStringLiteral(".zip"));

    QString info = QStringLiteral("Dartomat diagnostics\nCreated: %1\n").arg(now.toString(Qt::ISODate));
    if (mInfoProvider) {
        info += mInfoProvider();
    }
    info += QStringLiteral("\nData folder: %1\nUnclear darts: %2\nDetection log: %3\n")
                .arg(QDir::toNativeSeparators(mDataFolder))
                .arg(mUnclearCount)
                .arg(mHasDetectionLog ? QStringLiteral("yes") : QStringLiteral("none -- the cameras didn't run on this "
                                                                               "computer (a Pi keeps its own)"));

    auto result = std::make_shared<ExportResult>();
    QThread *thread = QThread::create([result, dataFolder = mDataFolder, zipPath, root, info] {
        *result = writeZip(dataFolder, zipPath, root, info);
    });
    mThread = thread;
    connect(thread, &QThread::finished, this, [this, thread, result] {
        thread->deleteLater();
        mThread = nullptr;
        emit busyChanged();
        if (result->ok) {
            mLastExport = result->path;
            emit exportFinished(result->path);
        } else {
            emit exportFailed(result->message);
        }
    });
    thread->start();
    emit busyChanged();
    return true;
}

} // namespace dartomat::app

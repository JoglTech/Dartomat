#ifndef DARTOMAT_DETECTION_LOGGING_LOGGER_H
#define DARTOMAT_DETECTION_LOGGING_LOGGER_H

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>

namespace dartomat::detection {

enum class LogLevel
{
    Debug,
    Info,
    Warning,
    Error
};

std::string toString(LogLevel level);
std::optional<LogLevel> logLevelFromString(const std::string &text);

// Writes timestamped lines to the console and, once openFile() succeeded,
// to a file. Safe to use from several threads (each camera gets its own).
class Logger
{
public:
    static constexpr std::uintmax_t kDefaultMaxFileSize = 5 * 1024 * 1024;

    explicit Logger(LogLevel level = LogLevel::Info, bool logToConsole = true);

    void setLevel(LogLevel level);

    // Appends to `path`, creating missing folders. When the file would grow
    // beyond `maxFileSize` it is renamed to "<path>.1" (replacing an older
    // one), so logs can't fill up the Pi's SD card.
    bool openFile(const std::filesystem::path &path, std::uintmax_t maxFileSize = kDefaultMaxFileSize);

    void log(LogLevel level, const std::string &message);
    void debug(const std::string &message) { log(LogLevel::Debug, message); }
    void info(const std::string &message) { log(LogLevel::Info, message); }
    void warning(const std::string &message) { log(LogLevel::Warning, message); }
    void error(const std::string &message) { log(LogLevel::Error, message); }

private:
    void rotateFile();

    std::mutex mMutex;
    LogLevel mLevel;
    bool mLogToConsole;
    std::ofstream mFile;
    std::filesystem::path mFilePath;
    std::uintmax_t mMaxFileSize;
    std::uintmax_t mFileSize;
};

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_LOGGING_LOGGER_H

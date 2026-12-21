#include "logging/Logger.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <system_error>

namespace dartomat::detection {

namespace {

// Only called with the logger's mutex held (std::localtime isn't thread-safe).
std::string timestamp()
{
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    const auto milliseconds =
        std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;

    std::ostringstream stream;
    stream << std::put_time(std::localtime(&seconds), "%Y-%m-%d %H:%M:%S") << '.' << std::setw(3)
           << std::setfill('0') << milliseconds;
    return stream.str();
}

} // namespace

std::string toString(LogLevel level)
{
    switch (level) {
    case LogLevel::Debug:
        return "debug";
    case LogLevel::Info:
        return "info";
    case LogLevel::Warning:
        return "warning";
    case LogLevel::Error:
        return "error";
    }
    return "";
}

std::optional<LogLevel> logLevelFromString(const std::string &text)
{
    for (const LogLevel level : { LogLevel::Debug, LogLevel::Info, LogLevel::Warning, LogLevel::Error }) {
        if (text == toString(level)) {
            return level;
        }
    }
    return std::nullopt;
}

Logger::Logger(LogLevel level, bool logToConsole)
    : mLevel(level)
    , mLogToConsole(logToConsole)
    , mMaxFileSize(kDefaultMaxFileSize)
    , mFileSize(0)
{
}

void Logger::setLevel(LogLevel level)
{
    const std::lock_guard lock(mMutex);
    mLevel = level;
}

bool Logger::openFile(const std::filesystem::path &path, std::uintmax_t maxFileSize)
{
    const std::lock_guard lock(mMutex);

    std::error_code error;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), error);
    }
    mFile.close();
    mFile.clear();
    mFile.open(path, std::ios::app);
    if (!mFile.is_open()) {
        return false;
    }

    mFilePath = path;
    mMaxFileSize = maxFileSize;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    mFileSize = error ? 0 : size;
    return true;
}

void Logger::log(LogLevel level, const std::string &message)
{
    const std::lock_guard lock(mMutex);
    if (level < mLevel) {
        return;
    }

    const std::string line = timestamp() + " [" + toString(level) + "] " + message + '\n';
    if (mLogToConsole) {
        std::ostream &console = level >= LogLevel::Warning ? std::cerr : std::cout;
        console << line << std::flush;
    }
    if (mFile.is_open()) {
        if (mFileSize > 0 && mFileSize + line.size() > mMaxFileSize) {
            rotateFile();
        }
        mFile << line << std::flush;
        mFileSize += line.size();
    }
}

void Logger::rotateFile()
{
    mFile.close();

    std::filesystem::path previous = mFilePath;
    previous += ".1";
    std::error_code error;
    std::filesystem::remove(previous, error);
    std::filesystem::rename(mFilePath, previous, error);

    mFile.clear();
    mFile.open(mFilePath, std::ios::trunc);
    mFileSize = 0;
}

} // namespace dartomat::detection

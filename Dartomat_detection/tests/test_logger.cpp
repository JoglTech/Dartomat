// Unit tests for logging/Logger.

#include <algorithm>
#include <thread>
#include <vector>

#include "logging/Logger.h"
#include "tests/TestSupport.h"

using namespace dartomat::detection;

namespace {

void testLevelsAndFormat()
{
    const TemporaryFolder folder;
    const auto path = folder.getPath() / "new" / "folder" / "test.log";
    Logger logger(LogLevel::Warning, false);
    expect(logger.openFile(path), "log file opens, missing folders are created");
    logger.info("hidden");
    logger.error("shown");
    logger.setLevel(LogLevel::Debug);
    logger.debug("details");

    const std::string content = readFile(path);
    expect(content.find("hidden") == std::string::npos, "messages below the level are dropped");
    expect(content.find("[error] shown\n") != std::string::npos, "messages carry level and text");
    expect(content.find("[debug] details\n") != std::string::npos, "the level can be changed");
}

void testAppendsToExistingFile()
{
    const TemporaryFolder folder;
    const auto path = folder.getPath() / "test.log";
    writeFile(path, "before\n");
    Logger logger(LogLevel::Info, false);
    logger.openFile(path);
    logger.info("after");
    const std::string content = readFile(path);
    expect(content.starts_with("before\n") && content.find("after") != std::string::npos,
           "a restart keeps the previous log");
}

void testRotation()
{
    const TemporaryFolder folder;
    const auto path = folder.getPath() / "test.log";
    Logger logger(LogLevel::Info, false);
    logger.openFile(path, 200);
    for (int i = 0; i < 50; ++i) {
        logger.info("line " + std::to_string(i));
    }
    expect(std::filesystem::file_size(path) <= 200, "log file stays within the limit");
    expect(std::filesystem::file_size(path.string() + ".1") <= 200, "so does the previous one");
    expect(readFile(path).find("line 49") != std::string::npos, "the newest line is kept");
}

void testUnwritableFile()
{
    const TemporaryFolder folder;
    Logger logger(LogLevel::Info, false);
    expect(!logger.openFile(folder.getPath()), "opening a folder as log file fails");
    logger.info("still works");
}

void testSeveralThreads()
{
    const TemporaryFolder folder;
    const auto path = folder.getPath() / "test.log";
    Logger logger(LogLevel::Info, false);
    logger.openFile(path);
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t) {
        threads.emplace_back([&logger] {
            for (int i = 0; i < 200; ++i) {
                logger.info("message");
            }
        });
    }
    for (std::thread &thread : threads) {
        thread.join();
    }

    std::istringstream lines(readFile(path));
    std::string line;
    int complete = 0;
    int total = 0;
    while (std::getline(lines, line)) {
        ++total;
        complete += line.ends_with("[info] message") && std::count(line.begin(), line.end(), '[') == 1;
    }
    expect(total == 800 && complete == 800, "lines from several threads don't mix");
}

} // namespace

int main()
{
    testLevelsAndFormat();
    testAppendsToExistingFile();
    testRotation();
    testUnwritableFile();
    testSeveralThreads();
    return reportResult();
}

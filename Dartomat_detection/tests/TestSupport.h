#ifndef DARTOMAT_DETECTION_TESTS_TESTSUPPORT_H
#define DARTOMAT_DETECTION_TESTS_TESTSUPPORT_H

#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

inline int gFailures = 0;

inline void expect(bool condition, const std::string &description)
{
    if (!condition) {
        std::cerr << "FAILED: " << description << "\n";
        ++gFailures;
    }
}

inline int reportResult()
{
    if (gFailures > 0) {
        std::cerr << gFailures << " test(s) failed.\n";
        return 1;
    }
    std::cout << "All tests passed.\n";
    return 0;
}

// A fresh folder, removed with everything in it at the end of the scope.
class TemporaryFolder
{
public:
    TemporaryFolder()
    {
        // Tests may run at the same time: only a folder that didn't exist
        // before is really ours.
        do {
            mPath = std::filesystem::temp_directory_path()
                / ("dartomat-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        } while (!std::filesystem::create_directory(mPath));
    }
    ~TemporaryFolder()
    {
        std::error_code error;
        std::filesystem::remove_all(mPath, error);
    }
    TemporaryFolder(const TemporaryFolder &) = delete;
    TemporaryFolder &operator=(const TemporaryFolder &) = delete;

    const std::filesystem::path &getPath() const { return mPath; }

private:
    std::filesystem::path mPath;
};

inline void writeFile(const std::filesystem::path &path, const std::string &content)
{
    std::ofstream(path) << content;
}

inline std::string readFile(const std::filesystem::path &path)
{
    std::ostringstream content;
    content << std::ifstream(path).rdbuf();
    return content.str();
}

#endif // DARTOMAT_DETECTION_TESTS_TESTSUPPORT_H

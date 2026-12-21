#include "detection/Diagnostics.h"

#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <string>
#include <vector>

#include <opencv2/imgcodecs.hpp>

namespace dartomat::detection {

namespace {

constexpr std::size_t kMaxCases = 60; // about 1 MB each
constexpr const char *kNameFormat = "%Y-%m-%d_%H-%M-%S";
constexpr std::size_t kNameLength = 19;

// Only folders named by saveDiagnostics() may ever be deleted.
bool isCase(const std::filesystem::directory_entry &entry)
{
    const std::string name = entry.path().filename().string();
    return entry.is_directory() && !entry.is_symlink() && name.size() == kNameLength && name[10] == '_'
        && std::all_of(name.begin(), name.end(), [](unsigned char character) {
               return std::isdigit(character) || character == '-' || character == '_';
           });
}

void deleteOldCases(const std::filesystem::path &folder)
{
    std::vector<std::filesystem::path> cases;
    for (const auto &entry : std::filesystem::directory_iterator(folder)) {
        if (isCase(entry)) {
            cases.push_back(entry.path());
        }
    }
    std::sort(cases.begin(), cases.end()); // the names sort by time
    for (std::size_t i = 0; i + kMaxCases < cases.size(); ++i) {
        std::filesystem::remove_all(cases[i]);
    }
}

} // namespace

void saveDiagnostics(const BoardEvent &event, const std::filesystem::path &folder, Logger &logger)
{
    if (folder.empty()) {
        return;
    }
    const std::time_t now = std::time(nullptr);
    std::string name(kNameLength + 1, '\0');
    name.resize(std::strftime(name.data(), name.size(), kNameFormat, std::localtime(&now)));
    const std::filesystem::path target = folder / name;

    // Never let this disturb the detection itself.
    try {
        std::filesystem::create_directories(target);
        std::ofstream description(target / "description.txt");
        if (event.type != BoardEventType::Dart && event.type != BoardEventType::DartRemoved) {
            description << "Not recognized: " << event.problem << "\n";
        } else {
            description << (event.type == BoardEventType::Dart ? "Dart" : "Dart removed") << " at ("
                        << event.dart.position.x << ", " << event.dart.position.y << ") mm, seen by "
                        << event.dart.cameras << " cameras, off by " << event.dart.disagreement << " mm, "
                        << event.dart.wireDistance << " mm to the nearest wire\n";
        }
        for (const DartView &view : event.views) {
            const std::string camera = "camera" + std::to_string(view.camera + 1);
            description << camera << ": " << view.change.pixels << " pixels changed\n";
            const std::vector<int> quality { cv::IMWRITE_JPEG_QUALITY, 95 };
            cv::imwrite((target / (camera + "-before.jpg")).string(), view.before, quality);
            cv::imwrite((target / (camera + "-after.jpg")).string(), view.after, quality);
        }
        logger.info("Pictures saved in " + target.string());
        deleteOldCases(folder);
    } catch (const std::exception &error) {
        logger.warning("Cannot save the pictures in " + target.string() + ": " + error.what());
    }
}

} // namespace dartomat::detection

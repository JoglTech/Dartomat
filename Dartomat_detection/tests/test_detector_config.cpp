// Unit tests for config/ (DetectorConfig, ConfigFile).

#include "config/ConfigFile.h"
#include "tests/TestSupport.h"

using namespace dartomat::detection;

namespace {

const std::string kTwoCameras =
    R"("cameras": [ { "name": "cam1", "path": "/dev/a" }, { "name": "cam2", "path": "/dev/b" } ])";

ConfigLoadResult loadText(const std::string &text)
{
    const TemporaryFolder folder;
    const auto path = folder.getPath() / "detector.json";
    writeFile(path, text);
    return loadConfig(QString::fromStdString(path.string()));
}

bool contains(const std::vector<std::string> &messages, const std::string &part)
{
    for (const std::string &message : messages) {
        if (message.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void testSaveAndLoad()
{
    DetectorConfig config;
    config.boardName = "Keller";
    config.cameras = { { "left", "/dev/a", true }, { "right", "/dev/b", true }, { "top", "/dev/c", false } };
    config.capture = { 640, 480, 25, 300, 5000 };
    config.logging = { LogLevel::Debug, "/tmp/x.log" };

    const TemporaryFolder folder;
    const QString path = QString::fromStdString((folder.getPath() / "new" / "detector.json").string());
    expect(saveConfig(config, path), "configuration is saved, missing folders are created");
    const ConfigLoadResult result = loadConfig(path);
    expect(result.errors.empty() && result.warnings.empty(), "a saved configuration loads cleanly");
    if (!result.config) {
        return;
    }
    const DetectorConfig &loaded = *result.config;
    expect(loaded.boardName == "Keller", "board name survives");
    expect(loaded.cameras.size() == 3 && loaded.cameras[0].name == "left" && loaded.cameras[1].path == "/dev/b"
               && loaded.cameras[1].enabled && !loaded.cameras[2].enabled,
           "cameras survive");
    expect(loaded.capture.width == 640 && loaded.capture.height == 480 && loaded.capture.framesPerSecond == 25
               && loaded.capture.exposure == 300 && loaded.capture.whiteBalance == 5000,
           "capture settings survive");
    expect(loaded.logging.level == LogLevel::Debug && loaded.logging.file == "/tmp/x.log", "logging survives");
}

void testMissingKeysKeepDefaults()
{
    const ConfigLoadResult result = loadText("{" + kTwoCameras + "}");
    expect(result.config.has_value(), "cameras alone are enough");
    expect(result.config && result.config->capture.width == 1280 && result.config->cameras[0].enabled
               && result.config->boardName == "Dartomat Board",
           "everything else has defaults");
}

void testUnknownKeysWarn()
{
    const ConfigLoadResult result = loadText("{" + kTwoCameras + R"(, "capture": { "widht": 640 } })");
    expect(result.config.has_value(), "an unknown key doesn't prevent loading");
    expect(contains(result.warnings, "capture.widht"), "an unknown key is reported with its place");
}

void testErrors()
{
    expect(contains(loadConfig(QStringLiteral("/does/not/exist.json")).errors, "cannot open"), "missing file");
    expect(contains(loadText("{\n\n  \"a\": }").errors, "line 3"), "invalid JSON is reported with its line");
    expect(contains(loadText("[]").errors, "one object"), "a list at the top is rejected");
    expect(contains(loadText("{" + kTwoCameras + R"(, "capture": { "width": "wide" } })").errors, "capture.width"),
           "wrong type");
    expect(contains(loadText("{" + kTwoCameras + R"(, "capture": { "width": 12.5 } })").errors, "whole number"),
           "fraction");
    expect(contains(loadText("{" + kTwoCameras + R"(, "capture": { "exposure": 0 } })").errors, "exposure"),
           "value out of range");
    expect(contains(loadText("{" + kTwoCameras + R"(, "logging": { "level": "loud" } })").errors, "logging.level"),
           "unknown log level");
    expect(contains(loadText("{}").errors, "at least 2"), "no cameras");
    expect(!loadText("{}").config.has_value(), "no configuration is returned with errors");
}

void testValidateCameras()
{
    DetectorConfig config;
    config.cameras = { { "cam1", "/dev/a", true }, { "cam1", "/dev/a", true } };
    const auto problems = validate(config);
    expect(contains(problems, "name \"cam1\" is used twice"), "duplicate name");
    expect(contains(problems, "path \"/dev/a\" is used twice"), "duplicate path");

    config.cameras = { { "cam1", "/dev/a", true }, { "cam2", "/dev/b", false } };
    expect(contains(validate(config), "found 1"), "disabled cameras don't count");
}

} // namespace

int main()
{
    testSaveAndLoad();
    testMissingKeysKeepDefaults();
    testUnknownKeysWarn();
    testErrors();
    testValidateCameras();
    return reportResult();
}

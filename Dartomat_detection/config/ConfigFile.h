#ifndef DARTOMAT_DETECTION_CONFIG_CONFIGFILE_H
#define DARTOMAT_DETECTION_CONFIG_CONFIGFILE_H

#include <optional>
#include <string>
#include <vector>

#include <QString>

#include "config/DetectorConfig.h"

namespace dartomat::detection {

struct ConfigLoadResult
{
    // Set only if there are no errors.
    std::optional<DetectorConfig> config;
    std::vector<std::string> errors;
    // Unknown keys, most likely typos. The rest of the file is still used.
    std::vector<std::string> warnings;
};

// Reads and validates the JSON configuration. Missing keys keep their
// defaults; wrong types and invalid values are errors, never guesses.
ConfigLoadResult loadConfig(const QString &path);

// Writes the configuration, creating missing folders. An existing file is
// replaced only once the new one is written completely.
bool saveConfig(const DetectorConfig &config, const QString &path, std::string *error = nullptr);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_CONFIG_CONFIGFILE_H

#ifndef DARTOMAT_DETECTION_DETECTION_DIAGNOSTICS_H
#define DARTOMAT_DETECTION_DETECTION_DIAGNOSTICS_H

#include <filesystem>

#include "detection/BoardWatcher.h"
#include "logging/Logger.h"

namespace dartomat::detection {

// Saves what an event was concluded from in a new subfolder: every camera's
// picture before and after it, and a description. Deletes the oldest cases
// when there are too many. Does nothing if the folder is empty.
void saveDiagnostics(const BoardEvent &event, const std::filesystem::path &folder, Logger &logger);

} // namespace dartomat::detection

#endif // DARTOMAT_DETECTION_DETECTION_DIAGNOSTICS_H

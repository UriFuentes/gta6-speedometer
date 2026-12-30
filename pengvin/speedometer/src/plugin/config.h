#pragma once
#include <filesystem>

#include "core/settings.h"

// Writes the commented default ini if there is none. To one from an older version it adds the
// settings that are missing; what is already there is never changed. `withUnits` is false for the
// versions that only do mph or only km/h.
void writeDefaultConfig(const std::filesystem::path& ini, bool withUnits);
// Missing or unreadable values come back as the defaults.
Settings loadConfig(const std::filesystem::path& ini);
// Writes what the phone app can change; the rest of the file stays as it is.
void saveConfig(const std::filesystem::path& ini, const Settings& settings);

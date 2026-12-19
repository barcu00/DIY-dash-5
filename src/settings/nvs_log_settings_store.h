#pragma once

#include "logging/log_settings.h"

// Logging settings on the "dashcfg" partition, in their own namespace, so
// they never change the size of the main configuration record.
class NvsLogSettingsStore {
public:
    // Fills `settings` and returns true when a valid record exists.
    bool load(LogSettings& settings);
    bool save(const LogSettings& settings);
    bool erase();

    static constexpr const char* kNamespace = "logging";
    static constexpr const char* kKey = "settings";
};

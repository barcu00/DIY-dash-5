#include "settings/nvs_log_settings_store.h"

#include <Arduino.h>
#include <Preferences.h>

#include "settings/nvs_config_backend.h"

bool NvsLogSettingsStore::load(LogSettings& settings) {
    if (!ensureNvsPartition(NvsConfigBackend::kPartition)) return false;
    Preferences preferences;
    if (!preferences.begin(kNamespace, true, NvsConfigBackend::kPartition)) return false;
    LogSettings candidate{};
    const auto size = preferences.getBytesLength(kKey);
    const bool legacy = size == offsetof(LogSettings, combine);
    const bool read = (legacy || size == sizeof(candidate)) &&
                      preferences.getBytes(kKey, &candidate, size) == size;
    preferences.end();
    if (legacy && candidate.version == 1U) candidate.version = LogSettings::kVersion;
    else if (legacy) return false;
    if (!read || !candidate.normalize()) return false;
    settings = candidate;
    return true;
}

bool NvsLogSettingsStore::save(const LogSettings& settings) {
    if (!ensureNvsPartition(NvsConfigBackend::kPartition)) return false;
    Preferences preferences;
    if (!preferences.begin(kNamespace, false, NvsConfigBackend::kPartition)) return false;
    const bool ok = preferences.putBytes(kKey, &settings, sizeof(settings)) == sizeof(settings);
    preferences.end();
    if (!ok) Serial.println("[LOG] settings write failed");
    return ok;
}

bool NvsLogSettingsStore::erase() {
    if (!ensureNvsPartition(NvsConfigBackend::kPartition)) return false;
    Preferences preferences;
    if (!preferences.begin(kNamespace, false, NvsConfigBackend::kPartition)) return false;
    const bool ok = preferences.remove(kKey) || preferences.getBytesLength(kKey) == 0U;
    preferences.end();
    return ok;
}

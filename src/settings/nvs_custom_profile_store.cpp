#include "settings/nvs_custom_profile_store.h"

#include <Arduino.h>
#include <Preferences.h>

#include "logging/large_alloc.h"
#include "settings/nvs_config_backend.h"

bool NvsCustomProfileStore::load(CustomCanProfile& profile) {
    if (!ensureNvsPartition(NvsConfigBackend::kPartition)) return false;
    Preferences preferences;
    if (!preferences.begin(kNamespace, true, NvsConfigBackend::kPartition)) return false;
    // ~1.6 KB: read into PSRAM, never onto the loop stack.
    CustomCanProfile* candidate = createLarge<CustomCanProfile>();
    const bool read = candidate != nullptr &&
                      preferences.getBytesLength(kKey) == sizeof(CustomCanProfile) &&
                      preferences.getBytes(kKey, candidate, sizeof(CustomCanProfile)) ==
                          sizeof(CustomCanProfile);
    preferences.end();
    const bool valid = read && validateCustomProfile(*candidate, nullptr, 0U);
    if (valid) profile = *candidate;
    destroyLarge(candidate);
    return valid;
}

bool NvsCustomProfileStore::save(const CustomCanProfile& profile) {
    if (!ensureNvsPartition(NvsConfigBackend::kPartition)) return false;
    Preferences preferences;
    if (!preferences.begin(kNamespace, false, NvsConfigBackend::kPartition)) return false;
    const bool ok = preferences.putBytes(kKey, &profile, sizeof(profile)) == sizeof(profile);
    preferences.end();
    if (!ok) Serial.println("[CAN] custom profile write failed");
    return ok;
}

bool NvsCustomProfileStore::erase() {
    if (!ensureNvsPartition(NvsConfigBackend::kPartition)) return false;
    Preferences preferences;
    if (!preferences.begin(kNamespace, false, NvsConfigBackend::kPartition)) return false;
    const bool ok = preferences.remove(kKey) || preferences.getBytesLength(kKey) == 0U;
    preferences.end();
    return ok;
}

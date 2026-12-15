#pragma once

#include <cstddef>

#include <ArduinoJson.h>

#include "ecu/custom_profile.h"
#include "logging/log_settings.h"
#include "settings/app_config.h"

// JSON documents for the web configuration page. Values are in native
// units (bar, degC, km/h) exactly as stored; the page shows the unit names.
// Every tile of every layout bank is included, so a backup restores all.

// ArduinoJson memory in PSRAM on the device (a full configuration is
// ~40 KB of JSON).
class LargeAllocator : public ArduinoJson::Allocator {
public:
    void* allocate(std::size_t size) override;
    void deallocate(void* pointer) override;
    void* reallocate(void* pointer, std::size_t new_size) override;
    static LargeAllocator* instance();
};

void writeConfigJson(const AppConfig& config, const LogSettings& logging, JsonDocument& document);
// Applies the fields present in `source` on top of `config` and `logging`
// (absent fields keep their values). Returns false with a message when a
// value is out of range; the caller validates the whole result as well.
bool readConfigJson(JsonVariantConst source, AppConfig& config, LogSettings& logging,
                    char* error, std::size_t error_capacity);
// Parameters (with support for the configured source), layouts, profiles.
void writeCatalogJson(const AppConfig& config, JsonDocument& document);

// CUSTOM CAN profile. Each signal carries its frame (id, ext, dlc), so the
// page edits one flat table. Written under "customProfile" in backups.
void writeCustomProfileJson(const CustomCanProfile& profile, JsonObject out);
bool readCustomProfileJson(JsonVariantConst source, CustomCanProfile& profile,
                           char* error, std::size_t error_capacity);

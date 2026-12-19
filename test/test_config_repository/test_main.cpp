#include <array>
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <unity.h>

// Production changes caught: corrupt configuration being accepted, failed
// writes changing runtime state, or reset erasing without restoring defaults.

#include "settings/config_repository.h"
#include "settings/nvs_config_backend.h"
#include "ui/dashboard_layout.h"

namespace {
struct LegacyShiftLightConfigV1 {
    uint16_t start_rpm = 5500U;
    uint16_t red_rpm = 7000U;
    uint16_t max_rpm = 8000U;
};

struct LegacyTileConfigV2 {
    ParameterId parameter = ParameterId::Rpm;
    bool visible = true;
    uint8_t decimals = 0U;
    TileWarningConfig warning{};
};

struct LegacyAppConfigV1 {
    uint32_t schema_version = 1U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    LegacyShiftLightConfigV1 shift{};
    UnitSettings units{};
    std::array<LegacyTileConfigV2, AppConfig::kDashTileCount> dash_tiles{};
    std::array<LegacyTileConfigV2, AppConfig::kTrackTileCount> track_tiles{};
};

struct LegacyAppConfigV2 {
    uint32_t schema_version = 2U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<LegacyTileConfigV2, AppConfig::kDashTileCount> dash_tiles{};
    std::array<LegacyTileConfigV2, AppConfig::kTrackTileCount> track_tiles{};
};

struct LegacyTemperatureBarConfigV3 {
    bool enabled = false;
    float minimum_native = 40.0f;
    float ready_native = 75.0f;
    float maximum_native = 130.0f;
};

struct LegacyTileConfigV3 {
    ParameterId parameter = ParameterId::Rpm;
    bool visible = true;
    uint8_t decimals = 0U;
    TileWarningConfig warning{};
    LegacyTemperatureBarConfigV3 temperature_bar{};
};

struct LegacyAppConfigV3 {
    uint32_t schema_version = 3U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<LegacyTileConfigV3, AppConfig::kDashTileCount> dash_tiles{};
    std::array<LegacyTileConfigV3, AppConfig::kTrackTileCount> track_tiles{};
};

struct LegacyTileConfigV4 {
    ParameterId parameter = ParameterId::Rpm;
    bool visible = true;
    uint8_t decimals = 0U;
    TileWarningConfig warning{};
    LegacyTemperatureBarConfigV3 temperature_bar{};
    FlagActiveColor flag_active_color = FlagActiveColor::Yellow;
};

struct LegacyAppConfigV4 {
    uint32_t schema_version = 4U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<LegacyTileConfigV4, AppConfig::kDashTileCount> dash_tiles{};
    std::array<LegacyTileConfigV4, AppConfig::kTrackTileCount> track_tiles{};
};

template <std::size_t Count>
std::array<LegacyTileConfigV2, Count> legacyTiles(
    const std::array<TileConfig, Count>& current) {
    std::array<LegacyTileConfigV2, Count> legacy{};
    for (std::size_t i = 0; i < Count; ++i) {
        legacy[i].parameter = current[i].parameter;
        legacy[i].visible = current[i].visible;
        legacy[i].decimals = current[i].decimals;
        legacy[i].warning = current[i].warning;
    }
    return legacy;
}

LegacyAppConfigV2 legacyV2Defaults() {
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV2 legacy;
    legacy.data_source = defaults.data_source;
    legacy.brightness_percent = defaults.brightness_percent;
    legacy.can = defaults.can;
    legacy.shift = defaults.shift;
    legacy.units = defaults.units;
    legacy.dash_tiles = legacyTiles(defaults.dash_tiles);
    legacy.track_tiles = legacyTiles(defaults.track_tiles);
    return legacy;
}

template <std::size_t Count>
std::array<LegacyTileConfigV3, Count> legacyV3Tiles(
    const std::array<TileConfig, Count>& current) {
    std::array<LegacyTileConfigV3, Count> legacy{};
    for (std::size_t i = 0U; i < Count; ++i) {
        legacy[i].parameter = current[i].parameter;
        legacy[i].visible = current[i].visible;
        legacy[i].decimals = current[i].decimals;
        legacy[i].warning = current[i].warning;
        legacy[i].temperature_bar = {
            current[i].temperature_bar.enabled,
            current[i].temperature_bar.minimum_native,
            current[i].temperature_bar.ready_native,
            current[i].temperature_bar.maximum_native};
    }
    return legacy;
}

LegacyAppConfigV3 legacyV3Defaults() {
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV3 legacy;
    legacy.data_source = defaults.data_source;
    legacy.brightness_percent = defaults.brightness_percent;
    legacy.can = defaults.can;
    legacy.shift = defaults.shift;
    legacy.units = defaults.units;
    legacy.dash_tiles = legacyV3Tiles(defaults.dash_tiles);
    legacy.track_tiles = legacyV3Tiles(defaults.track_tiles);
    return legacy;
}

template <std::size_t Count>
std::array<LegacyTileConfigV4, Count> legacyV4Tiles(
    const std::array<TileConfig, Count>& current) {
    std::array<LegacyTileConfigV4, Count> legacy{};
    for (std::size_t i = 0U; i < Count; ++i) {
        legacy[i].parameter = current[i].parameter;
        legacy[i].visible = current[i].visible;
        legacy[i].decimals = current[i].decimals;
        legacy[i].warning = current[i].warning;
        legacy[i].temperature_bar = {
            current[i].temperature_bar.enabled,
            current[i].temperature_bar.minimum_native,
            current[i].temperature_bar.ready_native,
            current[i].temperature_bar.maximum_native};
        legacy[i].flag_active_color = current[i].flag_active_color;
    }
    return legacy;
}

LegacyAppConfigV4 legacyV4Defaults() {
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV4 legacy;
    legacy.data_source = defaults.data_source;
    legacy.brightness_percent = defaults.brightness_percent;
    legacy.can = defaults.can;
    legacy.shift = defaults.shift;
    legacy.units = defaults.units;
    legacy.dash_tiles = legacyV4Tiles(defaults.dash_tiles);
    legacy.track_tiles = legacyV4Tiles(defaults.track_tiles);
    return legacy;
}

class MemoryBackend : public ConfigBackend {
public:
    std::size_t storedSize() const override {
        return has_value ? stored_size : 0U;
    }

    bool read(void* data, std::size_t size) override {
        if (fail_reads || !has_value || size != stored_size) {
            return false;
        }
        std::memcpy(data, bytes.data(), size);
        if (corrupt_after_write && size > 0U) {
            static_cast<uint8_t*>(data)[size - 1U] ^= 0x01U;
        }
        return true;
    }

    bool write(const void* data, std::size_t size) override {
        if (fail_writes || size > bytes.size()) {
            return false;
        }
        std::memcpy(bytes.data(), data, size);
        stored_size = size;
        has_value = true;
        return true;
    }

    bool erase() override {
        if (fail_erases) {
            return false;
        }
        has_value = false;
        stored_size = 0U;
        return true;
    }

    // Room for legacy records: schema 11 is larger than the current AppConfig.
    std::array<uint8_t, sizeof(AppConfig) + 4096U> bytes{};
    std::size_t stored_size = 0U;
    bool has_value = false;
    bool fail_reads = false;
    bool corrupt_after_write = false;
    bool fail_writes = false;
    bool fail_erases = false;
};
}  // namespace

void test_nvs_backend_names_the_dedicated_configuration_partition() {
    TEST_ASSERT_EQUAL_STRING("dashcfg", NvsConfigBackend::kPartition);
}

void test_save_requires_readback_before_applying_runtime() {
    MemoryBackend backend;
    backend.fail_reads = true;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    AppConfig candidate = runtime;
    candidate.brightness_percent = 40U;

    TEST_ASSERT_FALSE(repository.saveCandidate(candidate, runtime));
    TEST_ASSERT_EQUAL_UINT8(100U, runtime.brightness_percent);
}

void test_save_rejects_mismatched_readback() {
    MemoryBackend backend;
    backend.corrupt_after_write = true;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    AppConfig candidate = runtime;
    candidate.racechrono.enabled = true;

    TEST_ASSERT_FALSE(repository.saveCandidate(candidate, runtime));
    TEST_ASSERT_FALSE(runtime.racechrono.enabled);
}

void test_missing_configuration_loads_safe_defaults() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig loaded{};

    const LoadResult result = repository.load(loaded);

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::DefaultsUsed),
                            static_cast<uint8_t>(result));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DataSource::Demo),
                            static_cast<uint8_t>(loaded.data_source));
}

void test_schema_mismatch_loads_safe_defaults() {
    MemoryBackend backend;
    AppConfig incompatible = AppConfig::defaults();
    incompatible.schema_version = 0U;
    TEST_ASSERT_TRUE(backend.write(&incompatible, sizeof(incompatible)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    const LoadResult result = repository.load(loaded);

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::DefaultsUsed),
                            static_cast<uint8_t>(result));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
}

void test_valid_configuration_round_trips_through_backend() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    AppConfig candidate = runtime;
    candidate.brightness_percent = 40U;
    candidate.dash_tiles[3].visible = false;

    TEST_ASSERT_TRUE(repository.saveCandidate(candidate, runtime));
    AppConfig reloaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Loaded),
                            static_cast<uint8_t>(repository.load(reloaded)));
    TEST_ASSERT_EQUAL_UINT8(40U, reloaded.brightness_percent);
    TEST_ASSERT_FALSE(reloaded.dash_tiles[3].visible);
}

void test_schema_v2_shift_values_above_new_limit_are_normalized_in_place() {
    MemoryBackend backend;
    LegacyAppConfigV2 stored = legacyV2Defaults();
    stored.brightness_percent = 40U;
    stored.dash_tiles[3].visible = false;
    stored.shift = ShiftLightConfig{8500U, 9500U, 10500U, 12000U, true};
    TEST_ASSERT_TRUE(backend.write(&stored, sizeof(stored)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT16(8500U, loaded.shift.start_rpm);
    TEST_ASSERT_EQUAL_UINT16(9500U, loaded.shift.red_rpm);
    TEST_ASSERT_EQUAL_UINT16(10000U, loaded.shift.flash_rpm);
    TEST_ASSERT_EQUAL_UINT16(10000U, loaded.shift.max_rpm);
    TEST_ASSERT_EQUAL_UINT8(40U, loaded.brightness_percent);
    TEST_ASSERT_FALSE(loaded.dash_tiles[3].visible);
    TEST_ASSERT_TRUE(loaded.dash_tiles[3].temperature_bar.enabled);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 75.0f, loaded.dash_tiles[3].temperature_bar.ready_native);
}

void test_schema_v3_migrates_all_fields_and_defaults_flag_color() {
    MemoryBackend backend;
    LegacyAppConfigV3 stored = legacyV3Defaults();
    stored.data_source = DataSource::Can;
    stored.brightness_percent = 40U;
    std::strncpy(stored.can.profile_id.data(), "bmw_ms43_stock",
                 stored.can.profile_id.size() - 1U);
    stored.can.bitrate = 500000U;
    stored.shift = ShiftLightConfig{5000U, 6500U, 7200U, 8000U, false};
    stored.units.temperature = TemperatureUnit::Fahrenheit;
    stored.dash_tiles[3].visible = false;
    stored.dash_tiles[3].warning = {
        true, WarningDirection::Above, 105.5f, 2.5f, 400U};
    stored.dash_tiles[3].temperature_bar = {
        true, 35.0f, 72.5f, 125.0f};
    stored.track_tiles[2].decimals = 2U;
    TEST_ASSERT_TRUE(backend.write(&stored, sizeof(stored)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DataSource::Can),
                            static_cast<uint8_t>(loaded.data_source));
    TEST_ASSERT_EQUAL_UINT8(40U, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_STRING("bmw_ms43_stock", loaded.can.profile_id.data());
    TEST_ASSERT_EQUAL_UINT16(7200U, loaded.shift.flash_rpm);
    TEST_ASSERT_FALSE(loaded.shift.flash_enabled);
    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(TemperatureUnit::Fahrenheit),
        static_cast<uint8_t>(loaded.units.temperature));
    TEST_ASSERT_FALSE(loaded.dash_tiles[3].visible);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 105.5f, loaded.dash_tiles[3].warning.threshold_native);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 72.5f, loaded.dash_tiles[3].temperature_bar.ready_native);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 125.0f, loaded.dash_tiles[3].temperature_bar.red_native);
    TEST_ASSERT_EQUAL_UINT8(2U, loaded.track_tiles[2].decimals);
    for (const TileConfig& tile : loaded.dash_tiles) {
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(FlagActiveColor::Yellow),
                                static_cast<uint8_t>(tile.flag_active_color));
    }
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.stored_size);
}

void test_schema_v4_migrates_red_threshold_from_previous_maximum() {
    MemoryBackend backend;
    LegacyAppConfigV4 stored = legacyV4Defaults();
    stored.dash_tiles[3].temperature_bar = {
        true, 35.0f, 72.5f, 123.5f};
    stored.dash_tiles[3].flag_active_color = FlagActiveColor::Green;
    TEST_ASSERT_TRUE(backend.write(&stored, sizeof(stored)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 123.5f, loaded.dash_tiles[3].temperature_bar.red_native);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 123.5f, loaded.dash_tiles[3].temperature_bar.maximum_native);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(FlagActiveColor::Green),
                            static_cast<uint8_t>(
                                loaded.dash_tiles[3].flag_active_color));
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.stored_size);
}

void test_schema_v2_normalization_write_failure_is_reported() {
    MemoryBackend backend;
    LegacyAppConfigV2 stored = legacyV2Defaults();
    stored.shift = ShiftLightConfig{8500U, 9500U, 10500U, 12000U, true};
    TEST_ASSERT_TRUE(backend.write(&stored, sizeof(stored)));
    backend.fail_writes = true;
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(LoadResult::MigrationWriteFailed),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT16(10000U, loaded.shift.max_rpm);
}

void test_schema_v2_custom_layout_gets_bar_defaults_for_its_parameters() {
    MemoryBackend backend;
    LegacyAppConfigV2 stored = legacyV2Defaults();
    stored.dash_tiles[0].parameter = ParameterId::Clt;
    stored.dash_tiles[3].parameter = ParameterId::Iat;
    TEST_ASSERT_TRUE(backend.write(&stored, sizeof(stored)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ParameterId::Clt),
                            static_cast<uint8_t>(loaded.dash_tiles[0].parameter));
    TEST_ASSERT_TRUE(loaded.dash_tiles[0].temperature_bar.enabled);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 75.0f, loaded.dash_tiles[0].temperature_bar.ready_native);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ParameterId::Iat),
                            static_cast<uint8_t>(loaded.dash_tiles[3].parameter));
    TEST_ASSERT_FALSE(loaded.dash_tiles[3].temperature_bar.enabled);
    TEST_ASSERT_FLOAT_WITHIN(
        0.001f, 40.0f, loaded.dash_tiles[3].temperature_bar.ready_native);
}

void test_schema_v1_is_migrated_without_losing_user_settings() {
    MemoryBackend backend;
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV1 legacy;
    legacy.data_source = DataSource::Can;
    legacy.brightness_percent = 40U;
    legacy.can = defaults.can;
    legacy.shift = LegacyShiftLightConfigV1{5000U, 6500U, 7800U};
    legacy.units = defaults.units;
    legacy.dash_tiles = legacyTiles(defaults.dash_tiles);
    legacy.track_tiles = legacyTiles(defaults.track_tiles);
    legacy.dash_tiles[3].visible = false;
    legacy.track_tiles[2].decimals = 2U;
    TEST_ASSERT_TRUE(backend.write(&legacy, sizeof(legacy)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    const LoadResult result = repository.load(loaded);

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(result));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_EQUAL_UINT8(40U, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DataSource::Can),
                            static_cast<uint8_t>(loaded.data_source));
    TEST_ASSERT_EQUAL_UINT16(5000U, loaded.shift.start_rpm);
    TEST_ASSERT_EQUAL_UINT16(6500U, loaded.shift.red_rpm);
    TEST_ASSERT_EQUAL_UINT16(7800U, loaded.shift.flash_rpm);
    TEST_ASSERT_EQUAL_UINT16(7800U, loaded.shift.max_rpm);
    TEST_ASSERT_TRUE(loaded.shift.flash_enabled);
    TEST_ASSERT_FALSE(loaded.dash_tiles[3].visible);
    TEST_ASSERT_EQUAL_UINT8(2U, loaded.track_tiles[2].decimals);
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.stored_size);
}

void test_schema_v1_high_shift_values_are_normalized_without_losing_settings() {
    MemoryBackend backend;
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV1 legacy;
    legacy.brightness_percent = 40U;
    legacy.can = defaults.can;
    legacy.shift = LegacyShiftLightConfigV1{9000U, 11000U, 13000U};
    legacy.units = defaults.units;
    legacy.dash_tiles = legacyTiles(defaults.dash_tiles);
    legacy.track_tiles = legacyTiles(defaults.track_tiles);
    legacy.dash_tiles[3].visible = false;
    TEST_ASSERT_TRUE(backend.write(&legacy, sizeof(legacy)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT16(9000U, loaded.shift.start_rpm);
    TEST_ASSERT_EQUAL_UINT16(9900U, loaded.shift.red_rpm);
    TEST_ASSERT_EQUAL_UINT16(10000U, loaded.shift.flash_rpm);
    TEST_ASSERT_EQUAL_UINT16(10000U, loaded.shift.max_rpm);
    TEST_ASSERT_EQUAL_UINT8(40U, loaded.brightness_percent);
    TEST_ASSERT_FALSE(loaded.dash_tiles[3].visible);
}

void test_failed_v1_rewrite_reports_failure_but_keeps_migrated_runtime() {
    MemoryBackend backend;
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV1 legacy;
    legacy.brightness_percent = 40U;
    legacy.can = defaults.can;
    legacy.shift = LegacyShiftLightConfigV1{5000U, 6500U, 7800U};
    legacy.units = defaults.units;
    legacy.dash_tiles = legacyTiles(defaults.dash_tiles);
    legacy.track_tiles = legacyTiles(defaults.track_tiles);
    TEST_ASSERT_TRUE(backend.write(&legacy, sizeof(legacy)));
    backend.fail_writes = true;
    ConfigRepository repository(backend);
    AppConfig loaded{};

    const LoadResult result = repository.load(loaded);

    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(LoadResult::MigrationWriteFailed),
        static_cast<uint8_t>(result));
    TEST_ASSERT_EQUAL_UINT8(40U, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_UINT16(7800U, loaded.shift.flash_rpm);
    TEST_ASSERT_EQUAL_UINT32(sizeof(LegacyAppConfigV1), backend.stored_size);
}

void test_failed_save_keeps_previous_runtime_configuration() {
    MemoryBackend backend;
    backend.fail_writes = true;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    AppConfig candidate = runtime;
    candidate.brightness_percent = 40U;

    TEST_ASSERT_FALSE(repository.saveCandidate(candidate, runtime));
    TEST_ASSERT_EQUAL_UINT8(100U, runtime.brightness_percent);
}

void test_invalid_candidate_is_not_written_or_applied() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    AppConfig candidate = runtime;
    candidate.shift =
        ShiftLightConfig{7000U, 6000U, 5000U, 5000U, true};

    TEST_ASSERT_FALSE(repository.saveCandidate(candidate, runtime));
    TEST_ASSERT_FALSE(backend.has_value);
    TEST_ASSERT_EQUAL_UINT16(5500U, runtime.shift.start_rpm);
}

void test_reset_erases_storage_and_restores_defaults_only_after_success() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    runtime.brightness_percent = 30U;

    TEST_ASSERT_TRUE(repository.reset(runtime));
    TEST_ASSERT_EQUAL_UINT8(100U, runtime.brightness_percent);
    TEST_ASSERT_FALSE(backend.has_value);

    runtime.brightness_percent = 30U;
    backend.fail_erases = true;
    TEST_ASSERT_FALSE(repository.reset(runtime));
    TEST_ASSERT_EQUAL_UINT8(30U, runtime.brightness_percent);
}

void test_reset_dash_layout_preserves_track_and_other_settings() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    runtime.brightness_percent = 40U;
    runtime.dash_tiles[0].visible = false;
    runtime.track_tiles[0].visible = false;

    TEST_ASSERT_TRUE(repository.resetLayout(PageId::Dash, runtime));

    TEST_ASSERT_TRUE(runtime.dash_tiles[0].visible);
    TEST_ASSERT_FALSE(runtime.track_tiles[0].visible);
    TEST_ASSERT_EQUAL_UINT8(40U, runtime.brightness_percent);
}

void test_reset_track_layout_preserves_dash_and_other_settings() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    runtime.data_source = DataSource::Can;
    runtime.dash_tiles[0].visible = false;
    runtime.track_tiles[0].visible = false;

    TEST_ASSERT_TRUE(repository.resetLayout(PageId::Track, runtime));

    TEST_ASSERT_FALSE(runtime.dash_tiles[0].visible);
    TEST_ASSERT_TRUE(runtime.track_tiles[0].visible);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DataSource::Can),
                            static_cast<uint8_t>(runtime.data_source));
}

void test_failed_layout_reset_keeps_runtime_configuration() {
    MemoryBackend backend;
    backend.fail_writes = true;
    ConfigRepository repository(backend);
    AppConfig runtime = AppConfig::defaults();
    runtime.dash_tiles[0].visible = false;

    TEST_ASSERT_FALSE(repository.resetLayout(PageId::Dash, runtime));

    TEST_ASSERT_FALSE(runtime.dash_tiles[0].visible);
}

// Frozen schema-5 layout: changing today's slot counts must not change this
// binary fixture or migration will silently discard older user's settings.
struct LegacyAppConfigV5 {
    uint32_t schema_version = 5U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<TileConfig, 14> dash_tiles{};
    std::array<TileConfig, 12> track_tiles{};
};

void test_schema_v5_preserves_saved_tiles_when_adding_selectable_layouts() {
    const AppConfig defaults = AppConfig::defaults();
    LegacyAppConfigV5 legacy;
    legacy.can = defaults.can;
    legacy.dash_tiles = defaults.dash_tiles;
    for (std::size_t i = 0; i < 12U; ++i)
        legacy.track_tiles[i] = defaults.track_tiles[i];
    legacy.dash_tiles[0].visible = false;
    legacy.track_tiles[10].warning =
        {true, WarningDirection::Above, 110.5f, 2.5f, 400U};
    legacy.track_tiles[10].temperature_bar =
        {true, 35.0f, 72.5f, 112.0f, 130.0f};
    MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&legacy, sizeof(legacy)));
    ConfigRepository repository(backend);
    AppConfig loaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_FALSE(loaded.dash_tiles[0].visible);
    TEST_ASSERT_TRUE(loaded.track_tiles[10].warning.enabled);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 110.5f,
        loaded.track_tiles[10].warning.threshold_native);
    TEST_ASSERT_FLOAT_WITHIN(0.001f, 112.0f,
        loaded.track_tiles[10].temperature_bar.red_native);
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
}

void test_all_preset_banks_and_shared_scale_round_trip_without_losing_flags() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig candidate = AppConfig::defaults();
    candidate.dash_layout = DashboardLayout::SideGear;
    candidate.track_layout = DashboardLayout::ClassicDash;
    candidate.rpm_scale_max = 6700;
    for (auto page : {PageId::Dash, PageId::Track}) {
        for (std::size_t i = 0; i < 5; ++i) {
            auto tiles = layoutTiles(candidate, page, static_cast<DashboardLayout>(i));
            tiles[0].parameter = ParameterId::CheckEngine;
            tiles[0].visible = false;
            tiles[0].flag_active_color = FlagActiveColor::Red;
            tiles[1].warning = {true, WarningDirection::Above, 105.5f, 2.5f, 250};
            if(i==2) {
                tiles[6].parameter=page==PageId::Dash ? ParameterId::OilPressure:ParameterId::Clt;
                tiles[6].visible=false;
                tiles[6].warning={true,WarningDirection::Below,2.5f,.2f,0};
            }
        }
    }
    AppConfig runtime = AppConfig::defaults();
    TEST_ASSERT_TRUE(repository.saveCandidate(candidate, runtime));
    AppConfig loaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Loaded),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT16(6700, loaded.rpm_scale_max);
    TEST_ASSERT_EQUAL_UINT8(3, static_cast<uint8_t>(loaded.dash_layout));
    TEST_ASSERT_EQUAL_UINT8(0, static_cast<uint8_t>(loaded.track_layout));
    for (auto page : {PageId::Dash, PageId::Track}) {
        for (std::size_t i = 0; i < 5; ++i) {
            auto tiles = layoutTiles(loaded, page, static_cast<DashboardLayout>(i));
            TEST_ASSERT_FALSE(tiles[0].visible);
            TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(ParameterId::CheckEngine),
                static_cast<uint8_t>(tiles[0].parameter));
            TEST_ASSERT_EQUAL_UINT8(2, static_cast<uint8_t>(tiles[0].flag_active_color));
            TEST_ASSERT_TRUE(tiles[1].warning.enabled);
            TEST_ASSERT_FLOAT_WITHIN(0.001f, 105.5f, tiles[1].warning.threshold_native);
            if(i==2) {
                TEST_ASSERT_FALSE(tiles[6].visible);
                TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(page==PageId::Dash ? ParameterId::OilPressure:ParameterId::Clt),static_cast<uint8_t>(tiles[6].parameter));
                TEST_ASSERT_TRUE(tiles[6].warning.enabled);
                TEST_ASSERT_FLOAT_WITHIN(.001f,2.5f,tiles[6].warning.threshold_native);
            }
        }
    }
}

struct LegacyAppConfigV6 {
    uint32_t schema_version = 6;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<TileConfig,14> dash_tiles{};
    std::array<TileConfig,12> track_tiles{};
    DashboardLayout dash_layout = DashboardLayout::ClassicDash;
    DashboardLayout track_layout = DashboardLayout::ClassicTrack;
    uint16_t rpm_scale_max = 10000;
    std::array<AppConfig::TileBank,4> dash_alternate_tiles{};
    std::array<AppConfig::TileBank,4> track_alternate_tiles{};
};
void test_schema_v6_migration_preserves_all_layout_banks() {
    const auto defaults=AppConfig::defaults();
    LegacyAppConfigV6 old;
    old.can=defaults.can; old.shift=defaults.shift; old.units=defaults.units;
    old.dash_tiles=defaults.dash_tiles; old.track_tiles=defaults.track_tiles;
    std::copy_n(defaults.dash_alternate_tiles.begin(),4,old.dash_alternate_tiles.begin());
    std::copy_n(defaults.track_alternate_tiles.begin(),4,old.track_alternate_tiles.begin());
    old.dash_layout=DashboardLayout::StripStyle;
    old.track_layout=DashboardLayout::AnalogStyle;
    old.rpm_scale_max=6500;
    old.brightness_percent=60;
    old.dash_alternate_tiles[3][0].visible=false;
    old.track_alternate_tiles[1][1].flag_active_color=FlagActiveColor::Red;
    MemoryBackend backend; TEST_ASSERT_TRUE(backend.write(&old,sizeof(old)));
    ConfigRepository repo(backend); AppConfig loaded;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),static_cast<uint8_t>(repo.load(loaded)));
    TEST_ASSERT_EQUAL_UINT16(6500,loaded.rpm_scale_max);
    TEST_ASSERT_TRUE(loaded.warning_sound_enabled);
    TEST_ASSERT_EQUAL_UINT8(60,loaded.brightness_percent);
    TEST_ASSERT_EQUAL_UINT8(4,static_cast<uint8_t>(loaded.dash_layout));
    TEST_ASSERT_EQUAL_UINT8(2,static_cast<uint8_t>(loaded.track_layout));
    TEST_ASSERT_FALSE(loaded.dash_alternate_tiles[3][0].visible);
    TEST_ASSERT_EQUAL_UINT8(2,static_cast<uint8_t>(loaded.track_alternate_tiles[1][1].flag_active_color));
}
void test_warning_sound_round_trip_and_failed_save_preserves_runtime() {
    MemoryBackend backend; ConfigRepository repo(backend);
    auto runtime=AppConfig::defaults(); auto candidate=runtime;
    candidate.warning_sound_enabled=false;
    TEST_ASSERT_TRUE(repo.saveCandidate(candidate,runtime));
    AppConfig loaded; TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Loaded),static_cast<uint8_t>(repo.load(loaded)));
    TEST_ASSERT_FALSE(loaded.warning_sound_enabled);
    backend.fail_writes=true; candidate.warning_sound_enabled=true;
    TEST_ASSERT_FALSE(repo.saveCandidate(candidate,runtime));
    TEST_ASSERT_FALSE(runtime.warning_sound_enabled);
}
struct StoredAppConfigV7 {
    uint32_t schema_version=7;
    DataSource data_source=DataSource::Demo;
    uint8_t brightness_percent=100;
    CanSettings can{};ShiftLightConfig shift{};UnitSettings units{};
    std::array<TileConfig,14> dash_tiles{};
    std::array<TileConfig,12> track_tiles{};
    DashboardLayout dash_layout=DashboardLayout::ClassicDash;
    DashboardLayout track_layout=DashboardLayout::ClassicTrack;
    uint16_t rpm_scale_max=10000;
    std::array<AppConfig::TileBank,4> dash_alternate_tiles{},track_alternate_tiles{};
    bool warning_sound_enabled=true;
};
void test_schema_v7_migration_keeps_banks_and_sound() {
    const auto defaults=AppConfig::defaults();StoredAppConfigV7 old;
    old.can=defaults.can;old.dash_tiles=defaults.dash_tiles;old.track_tiles=defaults.track_tiles;
    std::copy_n(defaults.dash_alternate_tiles.begin(),4,old.dash_alternate_tiles.begin());
    std::copy_n(defaults.track_alternate_tiles.begin(),4,old.track_alternate_tiles.begin());
    old.warning_sound_enabled=false;old.rpm_scale_max=7500;
    old.dash_layout=DashboardLayout::StripStyle;
    old.dash_alternate_tiles[3][0].visible=false;
    MemoryBackend backend;TEST_ASSERT_TRUE(backend.write(&old,sizeof(old)));
    ConfigRepository repo(backend);AppConfig loaded;
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),static_cast<uint8_t>(repo.load(loaded)));
    TEST_ASSERT_FALSE(loaded.warning_sound_enabled);
    TEST_ASSERT_EQUAL_UINT16(7500,loaded.rpm_scale_max);
    TEST_ASSERT_FALSE(loaded.dash_alternate_tiles[3][0].visible);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::StripStyle),static_cast<uint8_t>(loaded.dash_layout));
}

struct StoredAppConfigV8 {
    uint32_t schema_version = 8U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<TileConfig, 14> dash_tiles{};
    std::array<TileConfig, 12> track_tiles{};
    DashboardLayout dash_layout = DashboardLayout::ClassicDash;
    DashboardLayout track_layout = DashboardLayout::ClassicTrack;
    uint16_t rpm_scale_max = 10000U;
    std::array<AppConfig::TileBank, 5> dash_alternate_tiles{};
    std::array<AppConfig::TileBank, 5> track_alternate_tiles{};
    bool warning_sound_enabled = true;
};

// Stored value of MODERN MOTORSPORT before schema 12 removed it.
constexpr auto kLegacyModernMotorsport = static_cast<DashboardLayout>(5);

StoredAppConfigV8 distinctV8Config() {
    const AppConfig defaults = AppConfig::defaults();
    StoredAppConfigV8 old;
    old.data_source = DataSource::Can;
    old.brightness_percent = 63U;
    old.can = defaults.can;
    std::strncpy(old.can.profile_id.data(), "bmw_ms43_stock",
                 old.can.profile_id.size() - 1U);
    old.can.bitrate = 250000U;
    old.can.timeout_ms = 875U;
    old.shift = {4200U, 6800U, 7600U, 8200U, false};
    old.units = defaults.units;
    old.units.speed = SpeedUnit::Mph;
    old.units.pressure = PressureUnit::Psi;
    old.dash_tiles = defaults.dash_tiles;
    old.track_tiles = defaults.track_tiles;
    old.dash_layout = kLegacyModernMotorsport;
    old.track_layout = DashboardLayout::StripStyle;
    old.rpm_scale_max = 8200U;
    std::copy_n(defaults.dash_alternate_tiles.begin(), 4, old.dash_alternate_tiles.begin());
    std::copy_n(defaults.track_alternate_tiles.begin(), 4, old.track_alternate_tiles.begin());
    old.dash_alternate_tiles[4] = defaults.dash_alternate_tiles[1];
    old.track_alternate_tiles[4] = defaults.track_alternate_tiles[1];
    old.warning_sound_enabled = false;
    for (std::size_t bank = 0U; bank < 5U; ++bank) {
        old.dash_alternate_tiles[bank][bank].visible = false;
        old.dash_alternate_tiles[bank][bank].decimals =
            static_cast<uint8_t>(bank);
        old.track_alternate_tiles[bank][bank + 1U].warning = {
            true, WarningDirection::Above,
            static_cast<float>(100U + bank), 2.5f,
            static_cast<uint16_t>(bank * 100U)};
    }
    return old;
}

void test_schema_v8_migration_is_lossless_and_initializes_racechrono_off() {
    const StoredAppConfigV8 old = distinctV8Config();
    MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, sizeof(old)));
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(LoadResult::Migrated),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_FALSE(loaded.racechrono.enabled);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(old.data_source),
                            static_cast<uint8_t>(loaded.data_source));
    TEST_ASSERT_EQUAL_UINT8(old.brightness_percent, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_MEMORY(&old.can, &loaded.can, sizeof(old.can));
    TEST_ASSERT_EQUAL_MEMORY(&old.shift, &loaded.shift, sizeof(old.shift));
    TEST_ASSERT_EQUAL_MEMORY(&old.units, &loaded.units, sizeof(old.units));
    TEST_ASSERT_EQUAL_MEMORY(old.dash_tiles.data(), loaded.dash_tiles.data(),
                             sizeof(old.dash_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.track_tiles.data(), loaded.track_tiles.data(),
                             sizeof(old.track_tiles));
    // The fifth bank was MODERN MOTORSPORT's and is dropped.
    TEST_ASSERT_EQUAL_MEMORY(old.dash_alternate_tiles.data(),
                             loaded.dash_alternate_tiles.data(),
                             sizeof(loaded.dash_alternate_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.track_alternate_tiles.data(),
                             loaded.track_alternate_tiles.data(),
                             sizeof(loaded.track_alternate_tiles));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::ClassicDash),
                            static_cast<uint8_t>(loaded.dash_layout));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(old.track_layout),
                            static_cast<uint8_t>(loaded.track_layout));
    TEST_ASSERT_EQUAL_UINT16(old.rpm_scale_max, loaded.rpm_scale_max);
    TEST_ASSERT_EQUAL(old.warning_sound_enabled,
                      loaded.warning_sound_enabled);
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.storedSize());
}

void test_failed_schema_v8_rewrite_keeps_migrated_runtime() {
    const StoredAppConfigV8 old = distinctV8Config();
    MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, sizeof(old)));
    backend.fail_writes = true;
    ConfigRepository repository(backend);
    AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(LoadResult::MigrationWriteFailed),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT8(63U, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_UINT16(8200U, loaded.rpm_scale_max);
    TEST_ASSERT_FALSE(loaded.warning_sound_enabled);
    TEST_ASSERT_FALSE(loaded.racechrono.enabled);
}

void test_racechrono_enable_setting_round_trips_in_schema_nine() {
    MemoryBackend backend;
    ConfigRepository repository(backend);
    AppConfig candidate = AppConfig::defaults();
    candidate.racechrono.enabled = true;
    AppConfig runtime{};
    TEST_ASSERT_TRUE(repository.saveCandidate(candidate, runtime));
    TEST_ASSERT_TRUE(runtime.racechrono.enabled);

    AppConfig loaded{};
    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(LoadResult::Loaded),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_TRUE(loaded.racechrono.enabled);
}
struct StoredAppConfigV9 {
    uint32_t schema_version = 9U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<TileConfig, 14> dash_tiles{};
    std::array<TileConfig, 12> track_tiles{};
    DashboardLayout dash_layout = DashboardLayout::ClassicDash;
    DashboardLayout track_layout = DashboardLayout::ClassicTrack;
    uint16_t rpm_scale_max = 10000U;
    std::array<AppConfig::TileBank, 5> dash_alternate_tiles{};
    std::array<AppConfig::TileBank, 5> track_alternate_tiles{};
    bool warning_sound_enabled = true;
    RaceChronoSettings racechrono{};
};

// Catches schema 10 dropping or shifting anything stored by schema 9, and
// new layout banks not getting their defaults.
void test_schema_v9_migration_keeps_everything_and_adds_new_layout_banks() {
    const StoredAppConfigV8 base = distinctV8Config();
    static StoredAppConfigV9 old;
    old.data_source = base.data_source;
    old.brightness_percent = base.brightness_percent;
    old.can = base.can;
    old.shift = base.shift;
    old.units = base.units;
    old.dash_tiles = base.dash_tiles;
    old.track_tiles = base.track_tiles;
    old.dash_layout = base.dash_layout;
    old.track_layout = base.track_layout;
    old.rpm_scale_max = base.rpm_scale_max;
    old.dash_alternate_tiles = base.dash_alternate_tiles;
    old.track_alternate_tiles = base.track_alternate_tiles;
    old.warning_sound_enabled = false;
    old.racechrono.enabled = true;
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, sizeof(old)));
    ConfigRepository repository(backend);
    static AppConfig loaded{};

    TEST_ASSERT_EQUAL_UINT8(
        static_cast<uint8_t>(LoadResult::Migrated),
        static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_TRUE(loaded.racechrono.enabled);
    TEST_ASSERT_FALSE(loaded.warning_sound_enabled);
    TEST_ASSERT_EQUAL_MEMORY(&old.can, &loaded.can, sizeof(old.can));
    TEST_ASSERT_EQUAL_MEMORY(&old.shift, &loaded.shift, sizeof(old.shift));
    TEST_ASSERT_EQUAL_MEMORY(old.dash_alternate_tiles.data(),
                             loaded.dash_alternate_tiles.data(),
                             sizeof(loaded.dash_alternate_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.track_alternate_tiles.data(),
                             loaded.track_alternate_tiles.data(),
                             sizeof(loaded.track_alternate_tiles));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::ClassicDash),
                            static_cast<uint8_t>(loaded.dash_layout));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::StripStyle),
                            static_cast<uint8_t>(loaded.track_layout));
    static const AppConfig defaults = AppConfig::defaults();
    // Field-wise: struct padding is not part of the contract.
    for (std::size_t bank = 0U; bank < AppConfig::kExtraLayoutCount; ++bank) {
        for (std::size_t slot = 0U; slot < AppConfig::kExtraTileCapacity; ++slot) {
            const TileConfig& expected = defaults.dash_extra_tiles[bank][slot];
            const TileConfig& actual = loaded.dash_extra_tiles[bank][slot];
            TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(expected.parameter),
                                    static_cast<uint8_t>(actual.parameter));
            TEST_ASSERT_EQUAL(expected.visible, actual.visible);
            TEST_ASSERT_EQUAL_UINT8(expected.decimals, actual.decimals);
            TEST_ASSERT_EQUAL(expected.warning.enabled, actual.warning.enabled);
            TEST_ASSERT_EQUAL(expected.temperature_bar.enabled,
                              actual.temperature_bar.enabled);
        }
    }
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.storedSize());
}

struct StoredAppConfigV10 {
    uint32_t schema_version = 10U;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<TileConfig, 14> dash_tiles{};
    std::array<TileConfig, 12> track_tiles{};
    DashboardLayout dash_layout = DashboardLayout::ClassicDash;
    DashboardLayout track_layout = DashboardLayout::ClassicTrack;
    uint16_t rpm_scale_max = 10000U;
    std::array<AppConfig::TileBank, 5> dash_alternate_tiles{};
    std::array<AppConfig::TileBank, 5> track_alternate_tiles{};
    bool warning_sound_enabled = true;
    RaceChronoSettings racechrono{};
    std::array<AppConfig::ExtraTileBank, AppConfig::kExtraLayoutCount> dash_extra_tiles{};
    std::array<AppConfig::ExtraTileBank, AppConfig::kExtraLayoutCount> track_extra_tiles{};
};
struct StoredAppConfigV11 : StoredAppConfigV10 {
    uint16_t trend_window_s = 15U;
};

// Fills a schema 10/11 record with distinct values: every original bank and
// every extra bank carries a marker in its own slot.
template <typename Stored>
void fillDistinctV10(Stored& old, uint32_t version) {
    const StoredAppConfigV8 base = distinctV8Config();
    static const AppConfig defaults = AppConfig::defaults();
    old.schema_version = version;
    old.data_source = base.data_source;
    old.brightness_percent = base.brightness_percent;
    old.can = base.can;
    old.shift = base.shift;
    old.units = base.units;
    old.dash_tiles = base.dash_tiles;
    old.track_tiles = base.track_tiles;
    old.rpm_scale_max = base.rpm_scale_max;
    old.dash_alternate_tiles = base.dash_alternate_tiles;
    old.track_alternate_tiles = base.track_alternate_tiles;
    old.warning_sound_enabled = false;
    old.racechrono.enabled = true;
    old.dash_extra_tiles = defaults.dash_extra_tiles;
    old.track_extra_tiles = defaults.track_extra_tiles;
    for (std::size_t bank = 0U; bank < AppConfig::kExtraLayoutCount; ++bank) {
        old.dash_extra_tiles[bank][bank].visible = false;
        old.track_extra_tiles[bank][(bank + 1U) % 5U].visible = false;
    }
}

template <typename Stored>
void assertSchema11ContentKept(const Stored& old, const AppConfig& loaded) {
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_TRUE(loaded.racechrono.enabled);
    TEST_ASSERT_FALSE(loaded.warning_sound_enabled);
    TEST_ASSERT_EQUAL_UINT8(old.brightness_percent, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_UINT16(old.rpm_scale_max, loaded.rpm_scale_max);
    TEST_ASSERT_EQUAL_MEMORY(&old.can, &loaded.can, sizeof(old.can));
    TEST_ASSERT_EQUAL_MEMORY(&old.shift, &loaded.shift, sizeof(old.shift));
    TEST_ASSERT_EQUAL_MEMORY(old.dash_tiles.data(), loaded.dash_tiles.data(),
                             sizeof(old.dash_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.track_tiles.data(), loaded.track_tiles.data(),
                             sizeof(old.track_tiles));
    // Banks 0..3 (CLASSIC .. STRIP STYLE) stay; bank 4 was MODERN MOTORSPORT.
    TEST_ASSERT_EQUAL_MEMORY(old.dash_alternate_tiles.data(),
                             loaded.dash_alternate_tiles.data(),
                             sizeof(loaded.dash_alternate_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.track_alternate_tiles.data(),
                             loaded.track_alternate_tiles.data(),
                             sizeof(loaded.track_alternate_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.dash_extra_tiles.data(), loaded.dash_extra_tiles.data(),
                             sizeof(old.dash_extra_tiles));
    TEST_ASSERT_EQUAL_MEMORY(old.track_extra_tiles.data(), loaded.track_extra_tiles.data(),
                             sizeof(old.track_extra_tiles));
    // Each later layout still reads its own bank under its new value.
    TEST_ASSERT_FALSE(layoutTiles(loaded, PageId::Dash, DashboardLayout::AnalogClassic)[3].visible);
    TEST_ASSERT_TRUE(layoutTiles(loaded, PageId::Dash, DashboardLayout::AnalogClassic)[2].visible);
    TEST_ASSERT_FALSE(layoutTiles(loaded, PageId::Track, DashboardLayout::Endurance)[3].visible);
    TEST_ASSERT_TRUE(layoutTiles(loaded, PageId::Track, DashboardLayout::Endurance)[2].visible);
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), sizeof(loaded));
}

// Catches schema 12 shifting any other layout's selection or bank, and a
// stored MODERN MOTORSPORT not falling back to the page default.
void test_schema_v11_migration_removes_modern_motorsport_and_keeps_other_layouts() {
    struct Case { uint8_t dash, track; DashboardLayout dash_after, track_after; };
    const Case cases[] = {
        {5U, 5U, DashboardLayout::ClassicDash, DashboardLayout::ClassicTrack},
        {6U, 10U, DashboardLayout::OemSport, DashboardLayout::AnalogTwin},
        {7U, 8U, DashboardLayout::TrackFocus, DashboardLayout::Endurance},
        {9U, 4U, DashboardLayout::AnalogClassic, DashboardLayout::StripStyle},
        {1U, 0U, DashboardLayout::ClassicTrack, DashboardLayout::ClassicDash},
        {2U, 3U, DashboardLayout::AnalogStyle, DashboardLayout::SideGear},
    };
    for (const Case& c : cases) {
        static StoredAppConfigV11 old;
        fillDistinctV10(old, 11U);
        old.trend_window_s = 5U;
        old.dash_layout = static_cast<DashboardLayout>(c.dash);
        old.track_layout = static_cast<DashboardLayout>(c.track);
        static MemoryBackend backend;
        TEST_ASSERT_TRUE(backend.write(&old, sizeof(old)));
        ConfigRepository repository(backend);
        static AppConfig loaded{};
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                                static_cast<uint8_t>(repository.load(loaded)));
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(c.dash_after),
                                static_cast<uint8_t>(loaded.dash_layout));
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(c.track_after),
                                static_cast<uint8_t>(loaded.track_layout));
        TEST_ASSERT_EQUAL_UINT16(5U, loaded.trend_window_s);
        assertSchema11ContentKept(old, loaded);
        TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.storedSize());
        static AppConfig reloaded{};
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Loaded),
                                static_cast<uint8_t>(repository.load(reloaded)));
        TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(c.dash_after),
                                static_cast<uint8_t>(reloaded.dash_layout));
    }
}

// Schema 10 goes through the same layout mapping as schema 11.
void test_schema_v10_migration_maps_layouts_like_schema_11() {
    static StoredAppConfigV10 old;
    fillDistinctV10(old, 10U);
    old.dash_layout = kLegacyModernMotorsport;
    old.track_layout = static_cast<DashboardLayout>(8U);  // ENDURANCE in schema 10
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, sizeof(old)));
    ConfigRepository repository(backend);
    static AppConfig loaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::ClassicDash),
                            static_cast<uint8_t>(loaded.dash_layout));
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::Endurance),
                            static_cast<uint8_t>(loaded.track_layout));
    TEST_ASSERT_EQUAL_UINT16(15U, loaded.trend_window_s);
    assertSchema11ContentKept(old, loaded);
}

// Schema 13 fills padding of schema 12 (can_ack): same size, told apart by
// version. Catches a stale padding byte enabling ACK, or v12 being dropped.
void test_schema_v12_migration_keeps_settings_and_turns_can_ack_off() {
    static AppConfig old;
    AppConfig::setDefaults(old);
    old.schema_version = 12U;
    old.brightness_percent = 60U;
    old.dash_layout = DashboardLayout::Endurance;
    old.can_ack = true;  // stands for whatever the padding byte held
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, offsetof(AppConfig, mapping)));
    ConfigRepository repository(backend);
    static AppConfig loaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Migrated),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_EQUAL_UINT32(AppConfig::kSchemaVersion, loaded.schema_version);
    TEST_ASSERT_FALSE(loaded.can_ack);
    TEST_ASSERT_EQUAL_UINT8(60U, loaded.brightness_percent);
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(DashboardLayout::Endurance),
                            static_cast<uint8_t>(loaded.dash_layout));
    TEST_ASSERT_EQUAL_UINT32(sizeof(AppConfig), backend.storedSize());
    static AppConfig reloaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Loaded),
                            static_cast<uint8_t>(repository.load(reloaded)));
}

void test_schema16_palette_and_custom_rgb_roundtrip() {
    static AppConfig old,loaded;
    AppConfig::setDefaults(old);
    old.schema_version=16;
    old.theme={4,3,4,5,7};
    old.dash_tiles[0].can_source=1;
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old,offsetof(AppConfig,theme)+8));
    ConfigRepository repo(backend);
    TEST_ASSERT_TRUE(repo.load(loaded)==LoadResult::Migrated);
    TEST_ASSERT_EQUAL_UINT8(1,loaded.dash_tiles[0].can_source);
    TEST_ASSERT_EQUAL_HEX32(0x55E3A0,loaded.theme.color(2));
    loaded.theme.rgb[2]=0x1234AB;
    TEST_ASSERT_TRUE(repo.saveCandidate(loaded,old));
    TEST_ASSERT_TRUE(repo.load(loaded)==LoadResult::Loaded);
    TEST_ASSERT_EQUAL_HEX32(0x1234AB,loaded.theme.color(2));
}

void test_schema15_keeps_sources_and_defaults_theme() {
    static AppConfig old;
    AppConfig::setDefaults(old);
    old.schema_version = 15;
    old.track_tiles[1].can_source = 2;
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, offsetof(AppConfig, theme)));
    ConfigRepository repo(backend);
    static AppConfig loaded;
    TEST_ASSERT_TRUE(repo.load(loaded) == LoadResult::Migrated);
    TEST_ASSERT_EQUAL_UINT8(2, loaded.track_tiles[1].can_source);
    TEST_ASSERT_EQUAL_UINT8(0, loaded.theme.preset);
    loaded.theme = DisplayTheme::make(2);
    TEST_ASSERT_TRUE(repo.saveCandidate(loaded,old));
    TEST_ASSERT_TRUE(repo.load(loaded) == LoadResult::Loaded);
    TEST_ASSERT_EQUAL_UINT8(3, loaded.theme.accent);
}

void test_schema14_preserves_mapping_and_clears_tile_padding() {
    static AppConfig old;
    AppConfig::setDefaults(old);
    old.schema_version = 14;
    old.mapping.offset = 32;
    old.track_tiles[1].can_source = 2;
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, offsetof(AppConfig, bus)));
    ConfigRepository repo(backend);
    static AppConfig loaded;
    TEST_ASSERT_TRUE(repo.load(loaded) == LoadResult::Migrated);
    TEST_ASSERT_EQUAL_INT(32, loaded.mapping.offset);
    TEST_ASSERT_EQUAL_UINT8(0, loaded.track_tiles[1].can_source);
}

void test_schema13_migration_preserves_ack() {
    static AppConfig old;
    AppConfig::setDefaults(old);
    old.schema_version = 13;
    old.can_ack = true;
    static MemoryBackend backend;
    TEST_ASSERT_TRUE(backend.write(&old, offsetof(AppConfig, mapping)));
    ConfigRepository repo(backend);
    static AppConfig loaded;
    TEST_ASSERT_TRUE(repo.load(loaded) == LoadResult::Migrated);
    TEST_ASSERT_TRUE(loaded.can_ack);
    TEST_ASSERT_EQUAL_INT(0, loaded.mapping.offset);
    TEST_ASSERT_EQUAL_UINT32(0, loaded.mapping.count);
}

void test_can_ack_round_trips_in_schema_13() {
    static MemoryBackend backend;
    ConfigRepository repository(backend);
    static AppConfig runtime{};
    static AppConfig candidate{};
    AppConfig::setDefaults(runtime);
    AppConfig::setDefaults(candidate);
    candidate.can_ack = true;
    TEST_ASSERT_TRUE(repository.saveCandidate(candidate, runtime));
    TEST_ASSERT_TRUE(runtime.can_ack);
    static AppConfig loaded{};
    TEST_ASSERT_EQUAL_UINT8(static_cast<uint8_t>(LoadResult::Loaded),
                            static_cast<uint8_t>(repository.load(loaded)));
    TEST_ASSERT_TRUE(loaded.can_ack);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_schema16_palette_and_custom_rgb_roundtrip);
    RUN_TEST(test_schema15_keeps_sources_and_defaults_theme);
    RUN_TEST(test_schema14_preserves_mapping_and_clears_tile_padding);
    RUN_TEST(test_schema13_migration_preserves_ack);
    RUN_TEST(test_schema_v12_migration_keeps_settings_and_turns_can_ack_off);
    RUN_TEST(test_can_ack_round_trips_in_schema_13);
    RUN_TEST(test_schema_v11_migration_removes_modern_motorsport_and_keeps_other_layouts);
    RUN_TEST(test_schema_v10_migration_maps_layouts_like_schema_11);
    RUN_TEST(test_schema_v9_migration_keeps_everything_and_adds_new_layout_banks);
    RUN_TEST(test_nvs_backend_names_the_dedicated_configuration_partition);
    RUN_TEST(test_save_requires_readback_before_applying_runtime);
    RUN_TEST(test_save_rejects_mismatched_readback);
    RUN_TEST(test_schema_v8_migration_is_lossless_and_initializes_racechrono_off);
    RUN_TEST(test_failed_schema_v8_rewrite_keeps_migrated_runtime);
    RUN_TEST(test_racechrono_enable_setting_round_trips_in_schema_nine);
    RUN_TEST(test_schema_v7_migration_keeps_banks_and_sound);
    RUN_TEST(test_schema_v6_migration_preserves_all_layout_banks);
    RUN_TEST(test_warning_sound_round_trip_and_failed_save_preserves_runtime);
    RUN_TEST(test_schema_v5_preserves_saved_tiles_when_adding_selectable_layouts);
    RUN_TEST(test_all_preset_banks_and_shared_scale_round_trip_without_losing_flags);
    RUN_TEST(test_missing_configuration_loads_safe_defaults);
    RUN_TEST(test_schema_mismatch_loads_safe_defaults);
    RUN_TEST(test_valid_configuration_round_trips_through_backend);
    RUN_TEST(test_schema_v2_shift_values_above_new_limit_are_normalized_in_place);
    RUN_TEST(test_schema_v3_migrates_all_fields_and_defaults_flag_color);
    RUN_TEST(test_schema_v4_migrates_red_threshold_from_previous_maximum);
    RUN_TEST(test_schema_v2_normalization_write_failure_is_reported);
    RUN_TEST(test_schema_v2_custom_layout_gets_bar_defaults_for_its_parameters);
    RUN_TEST(test_schema_v1_is_migrated_without_losing_user_settings);
    RUN_TEST(test_schema_v1_high_shift_values_are_normalized_without_losing_settings);
    RUN_TEST(test_failed_v1_rewrite_reports_failure_but_keeps_migrated_runtime);
    RUN_TEST(test_failed_save_keeps_previous_runtime_configuration);
    RUN_TEST(test_invalid_candidate_is_not_written_or_applied);
    RUN_TEST(test_reset_erases_storage_and_restores_defaults_only_after_success);
    RUN_TEST(test_reset_dash_layout_preserves_track_and_other_settings);
    RUN_TEST(test_reset_track_layout_preserves_dash_and_other_settings);
    RUN_TEST(test_failed_layout_reset_keeps_runtime_configuration);
    return UNITY_END();
}

#include "config_repository.h"

#include <memory>
#include <new>

#include <algorithm>
#include <cstring>
#include "ui/dashboard_layout.h"

namespace {
constexpr uint16_t kCurrentMaximumShiftRpm = 10000U;
constexpr uint16_t kShiftRpmStep = 100U;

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
void migrateTiles(const std::array<LegacyTileConfigV2, Count>& legacy,
                  std::array<TileConfig, Count>& migrated) {
    for (std::size_t i = 0U; i < Count; ++i) {
        migrated[i].parameter = legacy[i].parameter;
        migrated[i].visible = legacy[i].visible;
        migrated[i].decimals = legacy[i].decimals;
        migrated[i].warning = legacy[i].warning;
        migrated[i].temperature_bar =
            defaultTemperatureBarConfig(legacy[i].parameter);
    }
}

template <std::size_t Count>
void migrateTiles(const std::array<LegacyTileConfigV3, Count>& legacy,
                  std::array<TileConfig, Count>& migrated) {
    for (std::size_t i = 0U; i < Count; ++i) {
        migrated[i].parameter = legacy[i].parameter;
        migrated[i].visible = legacy[i].visible;
        migrated[i].decimals = legacy[i].decimals;
        migrated[i].warning = legacy[i].warning;
        migrated[i].temperature_bar = {
            legacy[i].temperature_bar.enabled,
            legacy[i].temperature_bar.minimum_native,
            legacy[i].temperature_bar.ready_native,
            legacy[i].temperature_bar.maximum_native,
            legacy[i].temperature_bar.maximum_native};
        migrated[i].flag_active_color = FlagActiveColor::Yellow;
    }
}

template <std::size_t Count>
void migrateTiles(const std::array<LegacyTileConfigV4, Count>& legacy,
                  std::array<TileConfig, Count>& migrated) {
    for (std::size_t i = 0U; i < Count; ++i) {
        migrated[i].parameter = legacy[i].parameter;
        migrated[i].visible = legacy[i].visible;
        migrated[i].decimals = legacy[i].decimals;
        migrated[i].warning = legacy[i].warning;
        migrated[i].temperature_bar = {
            legacy[i].temperature_bar.enabled,
            legacy[i].temperature_bar.minimum_native,
            legacy[i].temperature_bar.ready_native,
            legacy[i].temperature_bar.maximum_native,
            legacy[i].temperature_bar.maximum_native};
        migrated[i].flag_active_color = legacy[i].flag_active_color;
    }
}

bool normalizeLegacyShiftRange(ShiftLightConfig& shift);

// Schema 12 removed MODERN MOTORSPORT (stored value 5); the layouts after it
// moved down by one. A stored MODERN MOTORSPORT falls back to the page default.
DashboardLayout layoutFromSchema11(DashboardLayout stored, PageId page) {
    constexpr uint8_t kRemovedModernMotorsport = 5U;
    const auto value = static_cast<uint8_t>(stored);
    if (value == kRemovedModernMotorsport) {
        return page == PageId::Track ? DashboardLayout::ClassicTrack
                                     : DashboardLayout::ClassicDash;
    }
    return value > kRemovedModernMotorsport
        ? static_cast<DashboardLayout>(value - 1U) : stored;
}

// Schemas 8..11 keep five alternate banks; the fifth belonged to MODERN
// MOTORSPORT on both pages and is dropped.
template <typename Legacy>
void copySchema11Layouts(const Legacy& old, AppConfig& migrated) {
    migrated.dash_layout = layoutFromSchema11(old.dash_layout, PageId::Dash);
    migrated.track_layout = layoutFromSchema11(old.track_layout, PageId::Track);
    std::copy_n(old.dash_alternate_tiles.begin(), AppConfig::kAlternateLayoutCount,
                migrated.dash_alternate_tiles.begin());
    std::copy_n(old.track_alternate_tiles.begin(), AppConfig::kAlternateLayoutCount,
                migrated.track_alternate_tiles.begin());
}

struct LegacyAppConfigV6 {
    uint32_t schema_version = 6U;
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
    std::array<AppConfig::TileBank, 4> dash_alternate_tiles{};
    std::array<AppConfig::TileBank, 4> track_alternate_tiles{};
};

LoadResult migrateV6(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV6 old{};
    if (!backend.read(&old, sizeof(old)) || old.schema_version != 6U)
        return LoadResult::DefaultsUsed;
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = old.data_source;
    migrated.brightness_percent = old.brightness_percent;
    migrated.can = old.can;
    migrated.shift = old.shift;
    migrated.units = old.units;
    migrated.dash_tiles = old.dash_tiles;
    migrated.track_tiles = old.track_tiles;
    migrated.dash_layout = old.dash_layout;
    migrated.track_layout = old.track_layout;
    migrated.rpm_scale_max = old.rpm_scale_max;
    std::copy(old.dash_alternate_tiles.begin(), old.dash_alternate_tiles.end(), migrated.dash_alternate_tiles.begin());
    std::copy(old.track_alternate_tiles.begin(), old.track_alternate_tiles.end(), migrated.track_alternate_tiles.begin());
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) return LoadResult::DefaultsUsed;
    config = migrated;
    return backend.write(&config, sizeof(config))
        ? LoadResult::Migrated : LoadResult::MigrationWriteFailed;
}

struct LegacyAppConfigV7 {
    uint32_t schema_version = 7U;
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
    std::array<AppConfig::TileBank, 4> dash_alternate_tiles{};
    std::array<AppConfig::TileBank, 4> track_alternate_tiles{};
    bool warning_sound_enabled = true;
};

struct LegacyAppConfigV8 {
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

struct LegacyAppConfigV9 {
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

struct LegacyAppConfigV10 {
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

struct LegacyAppConfigV11 {
    uint32_t schema_version = 11U;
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
    uint16_t trend_window_s = 15U;
};

static_assert(sizeof(LegacyAppConfigV10) != sizeof(AppConfig) &&
              sizeof(LegacyAppConfigV11) != sizeof(AppConfig) &&
              sizeof(LegacyAppConfigV11) != sizeof(LegacyAppConfigV10) &&
              sizeof(LegacyAppConfigV9) != sizeof(AppConfig) &&
              sizeof(LegacyAppConfigV8) != sizeof(AppConfig) &&
              sizeof(LegacyAppConfigV7) != sizeof(AppConfig) &&
              sizeof(LegacyAppConfigV6) != sizeof(AppConfig),
              "schemas are told apart by their stored size");

// Schema 12 removes MODERN MOTORSPORT: its layout value and tile banks.
// Everything else is copied verbatim.
LoadResult migrateV11(ConfigBackend& backend, AppConfig& config) {
    std::unique_ptr<LegacyAppConfigV11> old(new (std::nothrow) LegacyAppConfigV11{});
    std::unique_ptr<AppConfig> migrated(new (std::nothrow) AppConfig{});
    if (!old || !migrated || !backend.read(old.get(), sizeof(LegacyAppConfigV11)) ||
        old->schema_version != 11U) {
        return LoadResult::DefaultsUsed;
    }
    AppConfig::setDefaults(*migrated);
    migrated->data_source = old->data_source;
    migrated->brightness_percent = old->brightness_percent;
    migrated->can = old->can;
    migrated->shift = old->shift;
    migrated->units = old->units;
    migrated->dash_tiles = old->dash_tiles;
    migrated->track_tiles = old->track_tiles;
    copySchema11Layouts(*old, *migrated);
    migrated->rpm_scale_max = old->rpm_scale_max;
    migrated->warning_sound_enabled = old->warning_sound_enabled;
    migrated->racechrono = old->racechrono;
    migrated->dash_extra_tiles = old->dash_extra_tiles;
    migrated->track_extra_tiles = old->track_extra_tiles;
    migrated->trend_window_s = old->trend_window_s;
    normalizeLegacyShiftRange(migrated->shift);
    migrated->resetTileSources();
    if ( !migrated->validate().valid) {
        return LoadResult::DefaultsUsed;
    }
    config = *migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

// Schema 11 appends the trend window; everything else is copied verbatim.
LoadResult migrateV10(ConfigBackend& backend, AppConfig& config) {
    std::unique_ptr<LegacyAppConfigV10> old(new (std::nothrow) LegacyAppConfigV10{});
    std::unique_ptr<AppConfig> migrated(new (std::nothrow) AppConfig{});
    if (!old || !migrated || !backend.read(old.get(), sizeof(LegacyAppConfigV10)) ||
        old->schema_version != 10U) {
        return LoadResult::DefaultsUsed;
    }
    AppConfig::setDefaults(*migrated);
    migrated->data_source = old->data_source;
    migrated->brightness_percent = old->brightness_percent;
    migrated->can = old->can;
    migrated->shift = old->shift;
    migrated->units = old->units;
    migrated->dash_tiles = old->dash_tiles;
    migrated->track_tiles = old->track_tiles;
    copySchema11Layouts(*old, *migrated);
    migrated->rpm_scale_max = old->rpm_scale_max;
    migrated->warning_sound_enabled = old->warning_sound_enabled;
    migrated->racechrono = old->racechrono;
    migrated->dash_extra_tiles = old->dash_extra_tiles;
    migrated->track_extra_tiles = old->track_extra_tiles;
    normalizeLegacyShiftRange(migrated->shift);
    migrated->resetTileSources();
    if ( !migrated->validate().valid) {
        return LoadResult::DefaultsUsed;
    }
    config = *migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

// Schema 10 only appends the banks of the new layouts: everything stored by
// schema 9 is copied verbatim and the new banks get their defaults.
LoadResult migrateV9(ConfigBackend& backend, AppConfig& config) {
    std::unique_ptr<LegacyAppConfigV9> old(new (std::nothrow) LegacyAppConfigV9{});
    std::unique_ptr<AppConfig> migrated(new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!old || !migrated || !backend.read(old.get(), sizeof(LegacyAppConfigV9)) ||
        old->schema_version != 9U) {
        return LoadResult::DefaultsUsed;
    }
    migrated->data_source = old->data_source;
    migrated->brightness_percent = old->brightness_percent;
    migrated->can = old->can;
    migrated->shift = old->shift;
    migrated->units = old->units;
    migrated->dash_tiles = old->dash_tiles;
    migrated->track_tiles = old->track_tiles;
    copySchema11Layouts(*old, *migrated);
    migrated->rpm_scale_max = old->rpm_scale_max;
    migrated->warning_sound_enabled = old->warning_sound_enabled;
    migrated->racechrono = old->racechrono;
    normalizeLegacyShiftRange(migrated->shift);
    migrated->resetTileSources();
    if ( !migrated->validate().valid) {
        return LoadResult::DefaultsUsed;
    }
    config = *migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

LoadResult migrateV8(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV8 old{};
    if (!backend.read(&old, sizeof(old)) || old.schema_version != 8U) {
        return LoadResult::DefaultsUsed;
    }
    // Heap working copy: AppConfig is ~12 KB and load() runs on the
    // loop-task stack at boot.
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = old.data_source;
    migrated.brightness_percent = old.brightness_percent;
    migrated.can = old.can;
    migrated.shift = old.shift;
    migrated.units = old.units;
    migrated.dash_tiles = old.dash_tiles;
    migrated.track_tiles = old.track_tiles;
    copySchema11Layouts(old, migrated);
    migrated.rpm_scale_max = old.rpm_scale_max;
    migrated.warning_sound_enabled = old.warning_sound_enabled;
    migrated.racechrono.enabled = false;
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) {
        return LoadResult::DefaultsUsed;
    }
    config = migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

LoadResult migrateV7(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV7 old{};
    if (!backend.read(&old, sizeof(old)) || old.schema_version != 7U)
        return LoadResult::DefaultsUsed;
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = old.data_source;
    migrated.brightness_percent = old.brightness_percent;
    migrated.can = old.can; migrated.shift = old.shift; migrated.units = old.units;
    migrated.dash_tiles = old.dash_tiles; migrated.track_tiles = old.track_tiles;
    migrated.dash_layout = old.dash_layout; migrated.track_layout = old.track_layout;
    migrated.rpm_scale_max = old.rpm_scale_max;
    migrated.warning_sound_enabled = old.warning_sound_enabled;
    std::copy(old.dash_alternate_tiles.begin(), old.dash_alternate_tiles.end(), migrated.dash_alternate_tiles.begin());
    std::copy(old.track_alternate_tiles.begin(), old.track_alternate_tiles.end(), migrated.track_alternate_tiles.begin());
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) return LoadResult::DefaultsUsed;
    config = migrated;
    return backend.write(&config, sizeof(config)) ? LoadResult::Migrated : LoadResult::MigrationWriteFailed;
}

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

LoadResult migrateV5(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV5 legacy{};
    if (!backend.read(&legacy, sizeof(legacy)) || legacy.schema_version != 5U)
        return LoadResult::DefaultsUsed;
    // Heap working copy: AppConfig is ~12 KB and load() runs on the
    // loop-task stack at boot.
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = legacy.data_source;
    migrated.brightness_percent = legacy.brightness_percent;
    migrated.can = legacy.can;
    migrated.shift = legacy.shift;
    migrated.units = legacy.units;
    migrated.dash_tiles = legacy.dash_tiles;
    migrated.track_tiles = legacy.track_tiles;
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) return LoadResult::DefaultsUsed;
    config = migrated;
    return backend.write(&config, sizeof(config))
        ? LoadResult::Migrated : LoadResult::MigrationWriteFailed;
}

LoadResult migrateV1(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV1 legacy{};
    if (!backend.read(&legacy, sizeof(legacy)) || legacy.schema_version != 1U) {
        return LoadResult::DefaultsUsed;
    }

    // Heap working copy: AppConfig is ~12 KB and load() runs on the
    // loop-task stack at boot.
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = legacy.data_source;
    migrated.brightness_percent = legacy.brightness_percent;
    migrated.can = legacy.can;
    migrated.shift.start_rpm = legacy.shift.start_rpm;
    migrated.shift.red_rpm = legacy.shift.red_rpm;
    migrated.shift.flash_rpm = legacy.shift.max_rpm;
    migrated.shift.max_rpm = legacy.shift.max_rpm;
    migrated.shift.flash_enabled = true;
    migrated.units = legacy.units;
    migrateTiles(legacy.dash_tiles, migrated.dash_tiles);
    migrateTiles(legacy.track_tiles, migrated.track_tiles);
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) {
        return LoadResult::DefaultsUsed;
    }

    config = migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

LoadResult migrateV2(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV2 legacy{};
    if (!backend.read(&legacy, sizeof(legacy)) || legacy.schema_version != 2U) {
        return LoadResult::DefaultsUsed;
    }

    // Heap working copy: AppConfig is ~12 KB and load() runs on the
    // loop-task stack at boot.
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = legacy.data_source;
    migrated.brightness_percent = legacy.brightness_percent;
    migrated.can = legacy.can;
    migrated.shift = legacy.shift;
    migrated.units = legacy.units;
    migrateTiles(legacy.dash_tiles, migrated.dash_tiles);
    migrateTiles(legacy.track_tiles, migrated.track_tiles);
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) {
        return LoadResult::DefaultsUsed;
    }

    config = migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

LoadResult migrateV3(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV3 legacy{};
    if (!backend.read(&legacy, sizeof(legacy)) || legacy.schema_version != 3U) {
        return LoadResult::DefaultsUsed;
    }

    // Heap working copy: AppConfig is ~12 KB and load() runs on the
    // loop-task stack at boot.
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = legacy.data_source;
    migrated.brightness_percent = legacy.brightness_percent;
    migrated.can = legacy.can;
    migrated.shift = legacy.shift;
    migrated.units = legacy.units;
    migrateTiles(legacy.dash_tiles, migrated.dash_tiles);
    migrateTiles(legacy.track_tiles, migrated.track_tiles);
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) {
        return LoadResult::DefaultsUsed;
    }

    config = migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

LoadResult migrateV4(ConfigBackend& backend, AppConfig& config) {
    LegacyAppConfigV4 legacy{};
    if (!backend.read(&legacy, sizeof(legacy)) || legacy.schema_version != 4U) {
        return LoadResult::DefaultsUsed;
    }

    // Heap working copy: AppConfig is ~12 KB and load() runs on the
    // loop-task stack at boot.
    std::unique_ptr<AppConfig> migrated_storage(
        new (std::nothrow) AppConfig(AppConfig::defaults()));
    if (!migrated_storage) return LoadResult::DefaultsUsed;
    AppConfig& migrated = *migrated_storage;
    migrated.data_source = legacy.data_source;
    migrated.brightness_percent = legacy.brightness_percent;
    migrated.can = legacy.can;
    migrated.shift = legacy.shift;
    migrated.units = legacy.units;
    migrateTiles(legacy.dash_tiles, migrated.dash_tiles);
    migrateTiles(legacy.track_tiles, migrated.track_tiles);
    normalizeLegacyShiftRange(migrated.shift);
    migrated.resetTileSources();
    if ( !migrated.validate().valid) {
        return LoadResult::DefaultsUsed;
    }

    config = migrated;
    return backend.write(&config, sizeof(config))
               ? LoadResult::Migrated
               : LoadResult::MigrationWriteFailed;
}

bool normalizeLegacyShiftRange(ShiftLightConfig& shift) {
    if (shift.start_rpm <= kCurrentMaximumShiftRpm &&
        shift.red_rpm <= kCurrentMaximumShiftRpm &&
        shift.flash_rpm <= kCurrentMaximumShiftRpm &&
        shift.max_rpm <= kCurrentMaximumShiftRpm) {
        return false;
    }

    shift.max_rpm = std::min<uint16_t>(shift.max_rpm,
                                        kCurrentMaximumShiftRpm);
    shift.flash_rpm = std::min<uint16_t>(shift.flash_rpm, shift.max_rpm);
    const uint16_t red_limit = shift.flash_rpm >= kShiftRpmStep
        ? static_cast<uint16_t>(shift.flash_rpm - kShiftRpmStep)
        : 0U;
    shift.red_rpm = std::min<uint16_t>(
        shift.red_rpm, red_limit);
    const uint16_t start_limit = shift.red_rpm >= kShiftRpmStep
        ? static_cast<uint16_t>(shift.red_rpm - kShiftRpmStep)
        : 0U;
    shift.start_rpm = std::min<uint16_t>(
        shift.start_rpm, start_limit);
    return true;
}
}  // namespace

ConfigRepository::ConfigRepository(ConfigBackend& backend) : backend_(backend) {}

LoadResult ConfigRepository::load(AppConfig& config) {
    const std::size_t stored_size = backend_.storedSize();
    if (stored_size == sizeof(LegacyAppConfigV11)) {
        const auto migration = migrateV11(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV10)) {
        const auto migration = migrateV10(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV9)) {
        const auto migration = migrateV9(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV8)) {
        const auto migration = migrateV8(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV7)) {
        const auto migration = migrateV7(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV6)) {
        const auto migration = migrateV6(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV5)) {
        const LoadResult migration = migrateV5(backend_, config);
        if (migration != LoadResult::DefaultsUsed) return migration;
    }
    if (stored_size == sizeof(LegacyAppConfigV1)) {
        const LoadResult migration = migrateV1(backend_, config);
        if (migration != LoadResult::DefaultsUsed) {
            return migration;
        }
    }
    if (stored_size == sizeof(LegacyAppConfigV2)) {
        const LoadResult migration = migrateV2(backend_, config);
        if (migration != LoadResult::DefaultsUsed) {
            return migration;
        }
    }
    if (stored_size == sizeof(LegacyAppConfigV3)) {
        const LoadResult migration = migrateV3(backend_, config);
        if (migration != LoadResult::DefaultsUsed) {
            return migration;
        }
    }
    if (stored_size == sizeof(LegacyAppConfigV4)) {
        const LoadResult migration = migrateV4(backend_, config);
        if (migration != LoadResult::DefaultsUsed) {
            return migration;
        }
    }

    std::unique_ptr<AppConfig> candidate_storage(new (std::nothrow) AppConfig{});
    // Schema 13 only fills padding of schema 12 (can_ack), so both have the
    // same stored size and are told apart by their version.
    const bool before14 = stored_size == offsetof(AppConfig, mapping);
    const bool from15 = stored_size == offsetof(AppConfig, theme);
    const bool from16 = stored_size == offsetof(AppConfig, theme) + offsetof(DisplayTheme, rgb);
    const bool legacy = before14 || stored_size == offsetof(AppConfig, bus) || from15 || from16;
    if (!candidate_storage || (!legacy && stored_size != sizeof(AppConfig)) ||
        !backend_.read(candidate_storage.get(), stored_size) ||
        (before14 ? (candidate_storage->schema_version != 12U &&
                   candidate_storage->schema_version != 13U)
                : candidate_storage->schema_version != (from16 ? 16U : from15 ? 15U : legacy ? 14U : AppConfig::kSchemaVersion))) {
        AppConfig::setDefaults(config);
        return LoadResult::DefaultsUsed;
    }
    AppConfig& candidate = *candidate_storage;
    const bool from_v12 = candidate.schema_version == 12U;
    if (from_v12) {
        // The byte was padding in schema 12: never trust its content.
        candidate.can_ack = false;
    }
    if (legacy && !from15 && !from16) candidate.resetTileSources();
    candidate.schema_version = AppConfig::kSchemaVersion;

    const bool normalized = normalizeLegacyShiftRange(candidate.shift);
    if (!candidate.validate().valid) {
        AppConfig::setDefaults(config);
        return LoadResult::DefaultsUsed;
    }

    config = candidate;
    if (normalized || legacy) {
        if (!backend_.write(&config, sizeof(config)))
            return LoadResult::MigrationWriteFailed;
        return legacy ? LoadResult::Migrated : LoadResult::Loaded;
    }
    return LoadResult::Loaded;
}

// AppConfig is ~7.4 KB. Saving runs on the Arduino loop task, whose stack
// also carries the LVGL call chain, so the working copies live on the heap
// (PSRAM on the target) instead of the stack.
bool ConfigRepository::saveCandidate(const AppConfig& candidate,
                                     AppConfig& runtime_config) {
    std::unique_ptr<AppConfig> validated(new (std::nothrow) AppConfig(candidate));
    std::unique_ptr<AppConfig> stored(new (std::nothrow) AppConfig{});
    if (!validated || !stored) {
        return false;
    }
    if (validated->schema_version != AppConfig::kSchemaVersion ||
        !validated->validate().valid ||
        !backend_.write(validated.get(), sizeof(AppConfig))) {
        return false;
    }

    if (backend_.storedSize() != sizeof(AppConfig) ||
        !backend_.read(stored.get(), sizeof(AppConfig)) ||
        std::memcmp(stored.get(), validated.get(), sizeof(AppConfig)) != 0) {
        return false;
    }

    runtime_config = *stored;
    return true;
}

bool ConfigRepository::resetLayout(PageId page, AppConfig& runtime_config) {
    if (page != PageId::Dash && page != PageId::Track) {
        return false;
    }
    std::unique_ptr<AppConfig> candidate(
        new (std::nothrow) AppConfig(runtime_config));
    if (!candidate) {
        return false;
    }
    resetPageLayouts(*candidate, page);
    return saveCandidate(*candidate, runtime_config);
}

bool ConfigRepository::reset(AppConfig& runtime_config) {
    if (!backend_.erase()) {
        return false;
    }
    AppConfig::setDefaults(runtime_config);
    return true;
}

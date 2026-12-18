#pragma once
#include "settings/display_theme.h"
#include "ecu/can_id_mapping.h"

#include <array>
#include <cstddef>
#include <cstdint>

#include "telemetry/vehicle_state.h"
#include "ui/unit_presenter.h"

enum class PageId : uint8_t {
    Dash,
    Track,
    Settings,
};

enum class TileSize : uint8_t {
    Small,
    Wide,
    CompactRow,
    Hero,
    GearHero,
    CenteredSmall,
    Large,    // bordered, 96 px value, title and temperature bar
    Inline,   // borderless one-line label/value (status bands)
    Gauge,    // bordered mini needle gauge with value
    DialCenter,  // borderless value in a dial centre, unit or label below
    DialBadge,   // borderless value in the hexagon under a dial
};

enum class DashboardLayout : uint8_t {
    ClassicDash,
    ClassicTrack,
    AnalogStyle,
    SideGear,
    StripStyle,
    // Appended in schema 10; stored by value. Schema 12 removed MODERN
    // MOTORSPORT (old value 5): later layouts moved down by one.
    OemSport,
    TrackFocus,
    Endurance,
    AnalogClassic,
    AnalogTwin,
};

enum class WarningDirection : uint8_t {
    Above,
    Below,
};

enum class TileGroup : uint8_t {
    DashLeft,
    DashCenterWide,
    DashCenterSmall,
    DashRight,
    TrackLeft,
    TrackCenter,
    TrackRight,
};

struct TileAddress {
    PageId page = PageId::Dash;
    uint8_t slot = 0U;
};

struct ShiftLightConfig {
    uint16_t start_rpm = 5500U;
    uint16_t red_rpm = 7000U;
    uint16_t flash_rpm = 7500U;
    uint16_t max_rpm = 8000U;
    bool flash_enabled = true;
};

struct CanSettings {
    std::array<char, 32> profile_id{};
    uint32_t bitrate = 500000U;
    uint32_t timeout_ms = 500U;
};

struct TileWarningConfig {
    bool enabled = false;
    WarningDirection direction = WarningDirection::Above;
    float threshold_native = 0.0f;
    float hysteresis_native = 0.0f;
    uint16_t delay_ms = 0U;
};

struct TemperatureBarConfig {
    bool enabled = false;
    float minimum_native = 40.0f;
    float ready_native = 75.0f;
    float red_native = 115.0f;
    float maximum_native = 130.0f;
};

enum class FlagActiveColor : uint8_t {
    Yellow,
    Green,
    Red,
};

struct TileConfig {
    ParameterId parameter = ParameterId::Rpm;
    bool visible = true;
    uint8_t decimals = 0U;
    TileWarningConfig warning{};
    TemperatureBarConfig temperature_bar{};
    FlagActiveColor flag_active_color = FlagActiveColor::Yellow;
    uint8_t can_source = 0; // 0 merged, 1 chassis, 2 ECU (old tail padding)
};

TemperatureBarConfig defaultTemperatureBarConfig(ParameterId parameter);

struct ValidationResult {
    bool valid = true;
    bool shift_order_valid = true;
};

struct RaceChronoSettings {
    bool enabled = false;
};

static_assert(sizeof(TileConfig) == 44, "Preserve schema 14 tile layout");
struct CanBusSettings {
    std::array<char,32> chassis{{'n','o','n','e'}};
    uint8_t mode = 0; // legacy single, PT, ECU, OBD, custom
    uint8_t priority = 0; // auto, chassis, ECU
};

struct AppConfig {
    static constexpr uint32_t kSchemaVersion = 17U;
    static constexpr std::size_t kDashTileCount = 14U;
    static constexpr std::size_t kTrackTileCount = 12U;
    static constexpr std::size_t kLayoutTileCapacity = 14U;
    using TileBank = std::array<TileConfig, kLayoutTileCapacity>;
    // Layouts added in schema 10 (OEM SPORT .. ANALOG TWIN) use smaller banks.
    static constexpr std::size_t kExtraLayoutCount = 5U;
    static constexpr std::size_t kExtraTileCapacity = 12U;
    using ExtraTileBank = std::array<TileConfig, kExtraTileCapacity>;

    uint32_t schema_version = kSchemaVersion;
    DataSource data_source = DataSource::Demo;
    uint8_t brightness_percent = 100U;
    CanSettings can{};
    ShiftLightConfig shift{};
    UnitSettings units{};
    std::array<TileConfig, kDashTileCount> dash_tiles{};
    std::array<TileConfig, kTrackTileCount> track_tiles{};
    DashboardLayout dash_layout = DashboardLayout::ClassicDash;
    DashboardLayout track_layout = DashboardLayout::ClassicTrack;
    uint16_t rpm_scale_max = 10000U;
    // One bank per original layout other than the page default.
    static constexpr std::size_t kAlternateLayoutCount = 4U;
    std::array<TileBank, kAlternateLayoutCount> dash_alternate_tiles{};
    std::array<TileBank, kAlternateLayoutCount> track_alternate_tiles{};
    bool warning_sound_enabled = true;
    RaceChronoSettings racechrono{};
    // Schema 13: acknowledge CAN frames (normal TWAI mode, still no
    // transmission). Needed when the ECU is the only other node, e.g. a
    // BMW MS43 on a bench or ECU-only harness: without an ACK it keeps
    // repeating its first frame. Sits in the padding before the extra
    // banks, so AppConfig keeps its size.
    bool can_ack = false;
    std::array<ExtraTileBank, kExtraLayoutCount> dash_extra_tiles{};
    std::array<ExtraTileBank, kExtraLayoutCount> track_extra_tiles{};
    // ENDURANCE trend window in seconds: 5, 10, 15 or 20 (schema 11).
    uint16_t trend_window_s = 15U;
    CanIdMapping mapping{};
    CanBusSettings bus{};
    alignas(4) DisplayTheme theme{};  // starts after schema 15 trailing padding

    void resetTileSources() {
        auto clear = [](auto& bank) { for (auto& t : bank) t.can_source = 0; };
        clear(dash_tiles); clear(track_tiles);
        for (auto& bank : dash_alternate_tiles) clear(bank);
        for (auto& bank : track_alternate_tiles) clear(bank);
        for (auto& bank : dash_extra_tiles) clear(bank);
        for (auto& bank : track_extra_tiles) clear(bank);
    }

    static AppConfig defaults();
    static void setDefaults(AppConfig& config);
    ValidationResult validate();
};

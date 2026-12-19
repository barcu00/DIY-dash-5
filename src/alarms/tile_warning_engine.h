#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "settings/app_config.h"
#include "telemetry/composite_telemetry_view.h"

enum class TileAlarmPhase : uint8_t {
    Safe,
    Pending,
    ActiveUnacknowledged,
    ActiveAcknowledged,
};

struct WarningModalData {
    TileAddress address{};
    ParameterId parameter = ParameterId::Rpm;
    float current_native = 0.0f;
    float threshold_native = 0.0f;
    uint8_t remaining_count = 0U;
    bool data_lost = false;
};

class TileWarningEngine {
public:
    void evaluate(const AppConfig& config, const CompositeTelemetryView& state,
                  uint32_t now_ms);
    void evaluate(const AppConfig& config, const VehicleState& state,
                  uint32_t now_ms);
    std::optional<WarningModalData> nextModal() const;
    void acknowledge(TileAddress address);
    bool isHighlighted(TileAddress address) const;
    bool isDataLost(TileAddress address) const;

private:
    static constexpr std::size_t kRuntimeCount =
        2U * AppConfig::kLayoutTileCapacity;
    // Runtime slots are addressed as DASH [0, cap) and TRACK [cap, 2*cap).
    static_assert(AppConfig::kDashTileCount == AppConfig::kLayoutTileCapacity,
                  "warning runtime indexing assumes DASH bank == capacity");

    struct RuntimeWarning {
        TileAlarmPhase phase = TileAlarmPhase::Safe;
        bool signature_valid = false;
        uint8_t can_source = 0;
        ParameterId parameter = ParameterId::Rpm;
        WarningDirection direction = WarningDirection::Above;
        float threshold_native = 0.0f;
        float hysteresis_native = 0.0f;
        uint16_t delay_ms = 0U;
        uint32_t pending_since_ms = 0U;
        float current_native = 0.0f;
        bool data_lost = false;
    };

    static std::optional<std::size_t> indexOf(TileAddress address);
    static TileAddress addressOf(std::size_t index);
    static const TileConfig& tileAt(const AppConfig& config,
                                    std::size_t index);
    static bool sameSignature(const RuntimeWarning& runtime,
                              const TileConfig& tile);
    static void setSignature(RuntimeWarning& runtime, const TileConfig& tile);
    static bool breached(const RuntimeWarning& runtime, float value);
    static bool returnedSafe(const RuntimeWarning& runtime, float value);
    static float priority(const RuntimeWarning& runtime);

    std::array<RuntimeWarning, kRuntimeCount> runtime_{};
    std::array<DashboardLayout, 2> evaluated_layouts_{
        DashboardLayout::ClassicDash, DashboardLayout::ClassicTrack};
};

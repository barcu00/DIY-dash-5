#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "telemetry/parameter_id.h"

enum class LogComparator : uint8_t {
    Above,
    Below,
};

// Data logging settings. Stored in their own NVS record (not in AppConfig),
// so logging adds nothing to the configuration copies kept in RAM.
struct LogSettings {
    static constexpr uint32_t kVersion = 2U;
    static constexpr uint32_t kSampleIntervalMs = 50U;  // 20 Hz
    static constexpr std::size_t kMaskWords = (parameterCount() + 31U) / 32U;
    static constexpr std::array<uint16_t, 5> kStopDelays{{5U, 10U, 30U, 60U, 120U}};

    uint32_t version = kVersion;
    bool auto_start = false;
    // false: log every parameter the current source supports.
    bool custom_selection = false;
    LogComparator comparator = LogComparator::Above;
    ParameterId trigger = ParameterId::Rpm;
    uint16_t stop_delay_s = 30U;
    float threshold_native = 1500.0f;
    std::array<uint32_t, kMaskWords> selected{};

    enum class Combine : uint8_t { Single, All, Any };
    Combine combine = Combine::Single;
    ParameterId second_trigger = ParameterId::Clt;
    LogComparator second_comparator = LogComparator::Above;
    float second_threshold = 80.0f;

    static LogSettings defaults() { return LogSettings{}; }
    // Repairs out-of-range fields; false when the record is not usable at all.
    bool normalize();
    bool isSelected(ParameterId parameter) const;
    void setSelected(ParameterId parameter, bool selected);
    std::size_t selectedCount() const;
};

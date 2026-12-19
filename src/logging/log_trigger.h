#pragma once

#include <cstdint>

#include "logging/log_settings.h"
#include "telemetry/vehicle_state.h"

enum class LogCommand : uint8_t {
    None,
    Start,
    Stop,
};

// Decides when logging starts and stops.
// - Manual START records until manual STOP; auto-stop does not apply.
// - Auto start: the trigger condition is true (an invalid value is false).
// - Auto stop: the condition stays false for the stop delay.
// - After a manual STOP, auto start waits until the condition was false
//   once, so it does not restart immediately.
class LogTrigger {
public:
    void manualStart();
    void manualStop();
    LogCommand update(const LogSettings& settings, const SignalValue& trigger,
                      bool recording, uint32_t now_ms, const SignalValue& second = {});
    bool manual() const { return manual_; }

    static bool conditionMet(const LogSettings& settings, const SignalValue& trigger);

private:
    bool manual_ = false;
    bool start_requested_ = false;
    bool stop_requested_ = false;
    bool armed_ = true;
    bool false_timing_ = false;
    uint32_t false_since_ms_ = 0U;
};

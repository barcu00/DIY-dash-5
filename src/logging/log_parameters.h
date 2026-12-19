#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "ecu/can_profile.h"
#include "telemetry/parameter_id.h"
#include "telemetry/vehicle_state.h"

// Where a loggable value comes from with the current settings.
enum class LogSource : uint8_t {
    Unavailable,  // not provided now (other profile, source or RaceChrono off)
    Engine,       // the active data source: CAN profile (incl. CUSTOM) or DEMO
    RaceChrono,   // GPS / lap channels from the phone (RaceChrono enabled)
    Odometer,     // ODO and trips, always available
};

const char* logSourceTag(LogSource source);  // "CAN", "DEMO", "RC", "ODO", "N/A"

// Parameters available for logging, in column order: engine values first,
// then RaceChrono, then odometer.
class LogParameterList {
public:
    static LogParameterList build(DataSource source, const CanProfile* profile,
                                  bool racechrono_enabled);
    std::size_t count() const { return count_; }
    ParameterId at(std::size_t index) const { return parameters_[index]; }
    // Source of any parameter (Unavailable when not in the list).
    LogSource sourceOf(ParameterId parameter) const;
    std::size_t countOf(LogSource source) const;
    // Short tag of a parameter's source: DEMO or CAN for engine values.
    const char* tagOf(ParameterId parameter) const;

private:
    std::array<ParameterId, parameterCount()> parameters_{};
    std::array<LogSource, parameterCount()> sources_{};  // by ParameterId
    std::size_t count_ = 0U;
    DataSource data_source_ = DataSource::Demo;
};

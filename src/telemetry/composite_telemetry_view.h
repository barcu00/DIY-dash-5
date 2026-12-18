#pragma once

#include "racechrono/racechrono_telemetry.h"
#include "telemetry/vehicle_state.h"

class OdometerModel;

class CompositeTelemetryView {
public:
    CompositeTelemetryView(const VehicleState& engine,
                           const RaceChronoTelemetry& racechrono,
                           const OdometerModel* odometer = nullptr,
                           const VehicleState* chassis = nullptr, const VehicleState* ecu = nullptr);

    const SignalValue& get(ParameterId id, uint8_t source = 0) const;
    const VehicleState* chassis() const { return chassis_; }
    const VehicleState* ecu() const { return ecu_; }
    bool availableFromSupplement(ParameterId id) const;
    const VehicleState& engineState() const;
    const RaceChronoTelemetry& raceChronoState() const;

private:
    const VehicleState& engine_;
    const RaceChronoTelemetry& racechrono_;
    const OdometerModel* odometer_;
    const VehicleState* chassis_;
    const VehicleState* ecu_;
};

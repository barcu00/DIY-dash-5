#include "composite_telemetry_view.h"

#include "odometer/odometer_model.h"
#include "racechrono/racechrono_channel_catalog.h"

CompositeTelemetryView::CompositeTelemetryView(
    const VehicleState& engine, const RaceChronoTelemetry& racechrono,
    const OdometerModel* odometer, const VehicleState* chassis, const VehicleState* ecu)
    : engine_(engine), racechrono_(racechrono), odometer_(odometer), chassis_(chassis), ecu_(ecu) {}

const SignalValue& CompositeTelemetryView::get(ParameterId id, uint8_t source) const {
    if (source && !isOdometerParameter(id) && !isRaceChronoParameter(id) &&
        engine_.source() != DataSource::Demo) {
        static const SignalValue missing{};
        auto* selected = source == 1 ? chassis_ : ecu_;
        return selected && engine_.source() == DataSource::Can ? selected->get(id) : missing;
    }
    if (isOdometerParameter(id) && odometer_ != nullptr) {
        return odometer_->get(id);
    }
    return isRaceChronoParameter(id) ? racechrono_.get(id) : engine_.get(id);
}

bool CompositeTelemetryView::availableFromSupplement(ParameterId id) const {
    if (isOdometerParameter(id)) {
        return odometer_ != nullptr && odometer_->get(id).valid;
    }
    return isRaceChronoParameter(id) && racechrono_.get(id).valid;
}

const VehicleState& CompositeTelemetryView::engineState() const {
    return engine_;
}

const RaceChronoTelemetry& CompositeTelemetryView::raceChronoState() const {
    return racechrono_;
}

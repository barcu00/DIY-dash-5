#include "logging/log_parameters.h"

#include "ecu/parameter_capabilities.h"
#include "racechrono/racechrono_channel_catalog.h"

const char* logSourceTag(LogSource source) {
    switch (source) {
        case LogSource::Engine: return "CAN";
        case LogSource::RaceChrono: return "RC";
        case LogSource::Odometer: return "ODO";
        case LogSource::Unavailable: break;
    }
    return "N/A";
}

LogParameterList LogParameterList::build(DataSource source, const CanProfile* profile,
                                         bool racechrono_enabled) {
    LogParameterList list;
    list.data_source_ = source;
    list.sources_.fill(LogSource::Unavailable);
    const ParameterCapabilities engine = ParameterCapabilities::forSource(source, profile);
    for (std::size_t i = 0U; i < engine.count(); ++i) {
        const ParameterId parameter = engine.at(i);
        if (isRaceChronoParameter(parameter) || isOdometerParameter(parameter)) continue;
        list.sources_[static_cast<std::size_t>(parameter)] = LogSource::Engine;
        list.parameters_[list.count_++] = parameter;
    }
    for (std::size_t i = 0U; i < parameterCount(); ++i) {
        const auto parameter = static_cast<ParameterId>(i);
        if (racechrono_enabled && isRaceChronoParameter(parameter) &&
            list.sources_[i] == LogSource::Unavailable) {
            list.sources_[i] = LogSource::RaceChrono;
            list.parameters_[list.count_++] = parameter;
        }
    }
    for (std::size_t i = 0U; i < parameterCount(); ++i) {
        const auto parameter = static_cast<ParameterId>(i);
        if (isOdometerParameter(parameter) && list.sources_[i] == LogSource::Unavailable) {
            list.sources_[i] = LogSource::Odometer;
            list.parameters_[list.count_++] = parameter;
        }
    }
    return list;
}

LogSource LogParameterList::sourceOf(ParameterId parameter) const {
    const auto index = static_cast<std::size_t>(parameter);
    return index < parameterCount() ? sources_[index] : LogSource::Unavailable;
}

const char* LogParameterList::tagOf(ParameterId parameter) const {
    const LogSource source = sourceOf(parameter);
    if (source == LogSource::Engine && data_source_ == DataSource::Demo) return "DEMO";
    return logSourceTag(source);
}

std::size_t LogParameterList::countOf(LogSource source) const {
    std::size_t count = 0U;
    for (std::size_t i = 0U; i < count_; ++i)
        count += sourceOf(parameters_[i]) == source ? 1U : 0U;
    return count;
}

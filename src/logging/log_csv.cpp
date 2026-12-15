#include "logging/log_csv.h"

#include <cmath>
#include <cstdio>

namespace {
bool append(char* output, std::size_t capacity, std::size_t& used, const char* format,
            const char* a = "", const char* b = "") {
    const int written = std::snprintf(output + used, capacity - used, format, a, b);
    if (written < 0 || static_cast<std::size_t>(written) >= capacity - used) return false;
    used += static_cast<std::size_t>(written);
    return true;
}

uint8_t decimalsFor(const ParameterDescriptor& descriptor) {
    if (descriptor.kind == ParameterKind::Flag) return 0U;
    if (descriptor.native_unit == NativeUnit::Seconds) return 3U;
    return descriptor.default_decimals;
}
}  // namespace

std::size_t writeLogHeader(char* output, std::size_t capacity,
                           const ParameterId* parameters, std::size_t count,
                           const UnitSettings& units) {
    if (output == nullptr || capacity == 0U) return 0U;
    std::size_t used = 0U;
    if (!append(output, capacity, used, "Time [s]")) return 0U;
    for (std::size_t i = 0U; i < count; ++i) {
        const ParameterDescriptor& descriptor = parameterDescriptor(parameters[i]);
        const PresentedValue unit = UnitPresenter::present(parameters[i], 0.0f, units);
        const bool has_unit = unit.unit != nullptr && unit.unit[0] != '\0' &&
                              descriptor.kind != ParameterKind::Flag;
        if (!(has_unit ? append(output, capacity, used, ",%s [%s]",
                                descriptor.short_name, unit.unit)
                       : append(output, capacity, used, ",%s", descriptor.short_name)))
            return 0U;
    }
    if (!append(output, capacity, used, "\n")) return 0U;
    return used;
}

std::size_t writeLogRow(char* output, std::size_t capacity, uint32_t elapsed_ms,
                        const ParameterId* parameters, std::size_t count,
                        const CompositeTelemetryView& view, const UnitSettings& units) {
    if (output == nullptr || capacity == 0U) return 0U;
    std::size_t used = 0U;
    int written = std::snprintf(output, capacity, "%u.%03u",
                                static_cast<unsigned>(elapsed_ms / 1000U),
                                static_cast<unsigned>(elapsed_ms % 1000U));
    if (written < 0 || static_cast<std::size_t>(written) >= capacity) return 0U;
    used = static_cast<std::size_t>(written);
    for (std::size_t i = 0U; i < count; ++i) {
        const SignalValue& signal = view.get(parameters[i]);
        if (!signal.valid || !std::isfinite(signal.value)) {
            if (used + 1U >= capacity) return 0U;
            output[used++] = ',';
            continue;
        }
        const ParameterDescriptor& descriptor = parameterDescriptor(parameters[i]);
        const PresentedValue value = UnitPresenter::present(parameters[i], signal.value, units);
        written = std::snprintf(output + used, capacity - used, ",%.*f",
                                static_cast<int>(decimalsFor(descriptor)),
                                static_cast<double>(value.value));
        if (written < 0 || static_cast<std::size_t>(written) >= capacity - used) return 0U;
        used += static_cast<std::size_t>(written);
    }
    if (used + 2U > capacity) return 0U;
    output[used++] = '\n';
    output[used] = '\0';
    return used;
}

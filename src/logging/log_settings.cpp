#include "logging/log_settings.h"

#include <cmath>

bool LogSettings::normalize() {
    if (version != kVersion) return false;
    auto_start = auto_start ? true : false;
    custom_selection = custom_selection ? true : false;
    if (comparator != LogComparator::Above && comparator != LogComparator::Below)
        comparator = LogComparator::Above;
    if (static_cast<std::size_t>(trigger) >= parameterCount()) trigger = ParameterId::Rpm;
    if (combine > Combine::Any || static_cast<std::size_t>(second_trigger) >= parameterCount()
        || second_comparator > LogComparator::Below || !std::isfinite(second_threshold)) return false;
    bool known_delay = false;
    for (const uint16_t delay : kStopDelays) known_delay = known_delay || delay == stop_delay_s;
    if (!known_delay) stop_delay_s = 30U;
    if (!std::isfinite(threshold_native)) threshold_native = 0.0f;
    // Bits past the last parameter carry no meaning.
    const std::size_t used_bits = parameterCount() % 32U;
    if (used_bits != 0U) selected[kMaskWords - 1U] &= (1UL << used_bits) - 1UL;
    return true;
}

bool LogSettings::isSelected(ParameterId parameter) const {
    const auto index = static_cast<std::size_t>(parameter);
    if (index >= parameterCount()) return false;
    return (selected[index / 32U] >> (index % 32U)) & 1UL;
}

void LogSettings::setSelected(ParameterId parameter, bool value) {
    const auto index = static_cast<std::size_t>(parameter);
    if (index >= parameterCount()) return;
    const uint32_t bit = 1UL << (index % 32U);
    if (value) selected[index / 32U] |= bit;
    else selected[index / 32U] &= ~bit;
}

std::size_t LogSettings::selectedCount() const {
    std::size_t count = 0U;
    for (std::size_t i = 0U; i < parameterCount(); ++i)
        count += isSelected(static_cast<ParameterId>(i)) ? 1U : 0U;
    return count;
}

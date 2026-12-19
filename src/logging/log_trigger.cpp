#include "logging/log_trigger.h"

void LogTrigger::manualStart() {
    manual_ = true;
    start_requested_ = true;
    stop_requested_ = false;
}

void LogTrigger::manualStop() {
    manual_ = false;
    stop_requested_ = true;
    start_requested_ = false;
    armed_ = false;
}

bool LogTrigger::conditionMet(const LogSettings& settings, const SignalValue& trigger) {
    if (!trigger.valid) return false;
    return settings.comparator == LogComparator::Above
               ? trigger.value > settings.threshold_native
               : trigger.value < settings.threshold_native;
}

LogCommand LogTrigger::update(const LogSettings& settings, const SignalValue& trigger,
                              bool recording, uint32_t now_ms, const SignalValue& second) {
    bool condition = conditionMet(settings, trigger);
    if (settings.combine != LogSettings::Combine::Single) {
        const bool other = second.valid && (settings.second_comparator == LogComparator::Above
            ? second.value > settings.second_threshold : second.value < settings.second_threshold);
        condition = settings.combine == LogSettings::Combine::All ? condition && other : condition || other;
    }
    if (!condition) armed_ = true;

    if (stop_requested_) {
        stop_requested_ = false;
        false_timing_ = false;
        return recording ? LogCommand::Stop : LogCommand::None;
    }
    if (start_requested_) {
        start_requested_ = false;
        false_timing_ = false;
        return recording ? LogCommand::None : LogCommand::Start;
    }
    if (recording && manual_) return LogCommand::None;
    if (!recording) manual_ = false;
    if (!settings.auto_start) {
        false_timing_ = false;
        return LogCommand::None;
    }

    if (!recording) {
        false_timing_ = false;
        return condition && armed_ ? LogCommand::Start : LogCommand::None;
    }
    if (condition) {
        false_timing_ = false;
        return LogCommand::None;
    }
    if (!false_timing_) {
        false_timing_ = true;
        false_since_ms_ = now_ms;
        return LogCommand::None;
    }
    if (now_ms - false_since_ms_ >= static_cast<uint32_t>(settings.stop_delay_s) * 1000U) {
        false_timing_ = false;
        return LogCommand::Stop;
    }
    return LogCommand::None;
}

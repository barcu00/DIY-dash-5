#include "logging/data_logger.h"

#include <cstring>

#include "ecu/parameter_capabilities.h"
#include "logging/large_alloc.h"
#include "logging/log_csv.h"

DataLogger::DataLogger(LogSink* sink) : sink_(sink) {}

DataLogger::~DataLogger() {
    if (status_.recording) stop(LogError::None);
    releaseSession();
}

void DataLogger::setSettings(const LogSettings& settings) {
    LogSettings candidate = settings;
    if (!candidate.normalize()) return;
    settings_ = candidate;
    settings_changed_ = true;
}

bool DataLogger::takeSettingsChanged() {
    const bool changed = settings_changed_;
    settings_changed_ = false;
    return changed;
}

void DataLogger::releaseSession() {
    releaseLarge(parameters_);
    releaseLarge(buffer_);
    parameters_ = nullptr;
    buffer_ = nullptr;
    used_ = 0U;
}

bool DataLogger::flush() {
    if (used_ == 0U) return true;
    const bool ok = sink_ != nullptr && sink_->write(buffer_, used_);
    used_ = 0U;
    return ok;
}

bool DataLogger::start(const UnitSettings& units, DataSource source,
                       const CanProfile* profile, uint32_t now_ms) {
    status_.error = LogError::None;
    if (sink_ == nullptr || !sink_->available()) {
        status_.error = LogError::NoCard;
        return false;
    }
    parameters_ = static_cast<ParameterId*>(allocateLarge(sizeof(ParameterId) * parameterCount()));
    buffer_ = static_cast<char*>(allocateLarge(kBufferBytes));
    if (parameters_ == nullptr || buffer_ == nullptr) {
        releaseSession();
        status_.error = LogError::OutOfMemory;
        return false;
    }
    std::size_t count = 0U;
    if (settings_.custom_selection) {
        for (std::size_t i = 0U; i < parameterCount(); ++i)
            if (settings_.isSelected(static_cast<ParameterId>(i)))
                parameters_[count++] = static_cast<ParameterId>(i);
    } else {
        const ParameterCapabilities capabilities = ParameterCapabilities::forSource(source, profile);
        for (std::size_t i = 0U; i < capabilities.count() && count < parameterCount(); ++i)
            parameters_[count++] = capabilities.at(i);
    }
    if (count == 0U) {
        releaseSession();
        status_.error = LogError::NoParameters;
        return false;
    }
    if (logRowCapacity(count) * 2U > kBufferBytes) count = kBufferBytes / 2U / 16U - 1U;
    if (!sink_->open(status_.file.data(), status_.file.size())) {
        releaseSession();
        status_.error = LogError::OpenFailed;
        return false;
    }
    units_ = units;
    used_ = writeLogHeader(buffer_, kBufferBytes, parameters_, count, units_);
    status_.columns = count;
    status_.rows = 0U;
    status_.elapsed_ms = 0U;
    status_.recording = true;
    started_ms_ = now_ms;
    next_sample_ms_ = now_ms;
    last_flush_ms_ = now_ms;
    return true;
}

void DataLogger::stop(LogError error) {
    if (status_.recording) {
        const bool flushed = flush();
        const bool closed = sink_ != nullptr && sink_->close();
        if (error == LogError::None && (!flushed || !closed)) error = LogError::WriteFailed;
    }
    status_.recording = false;
    status_.manual = false;
    status_.error = error;
    releaseSession();
}

void DataLogger::service(const CompositeTelemetryView& view, const UnitSettings& units,
                         DataSource source, const CanProfile* profile, uint32_t now_ms) {
    if (!status_.recording &&
        (!card_polled_ || now_ms - last_card_poll_ms_ >= kCardPollMs)) {
        card_polled_ = true;
        last_card_poll_ms_ = now_ms;
        status_.card = sink_ != nullptr && sink_->available();
        status_.free_bytes = status_.card ? sink_->freeBytes() : 0U;
    }

    const LogCommand command = trigger_.update(settings_, view.get(settings_.trigger),
                                               status_.recording, now_ms);
    if (command == LogCommand::Start) {
        if (start(units, source, profile, now_ms)) status_.manual = trigger_.manual();
        else trigger_.manualStop();  // do not retry every frame; wait for a new trigger
    } else if (command == LogCommand::Stop) {
        stop(LogError::None);
    }
    if (!status_.recording) return;

    if (static_cast<int32_t>(now_ms - next_sample_ms_) >= 0) {
        if (kBufferBytes - used_ < logRowCapacity(status_.columns) && !flush()) {
            stop(LogError::WriteFailed);
            return;
        }
        const std::size_t written = writeLogRow(buffer_ + used_, kBufferBytes - used_,
                                                now_ms - started_ms_, parameters_,
                                                status_.columns, view, units_);
        used_ += written;
        if (written != 0U) ++status_.rows;
        next_sample_ms_ += LogSettings::kSampleIntervalMs;
        // After a long stall keep the 20 Hz grid but do not burst old rows.
        if (static_cast<int32_t>(now_ms - next_sample_ms_) > 200)
            next_sample_ms_ = now_ms + LogSettings::kSampleIntervalMs;
    }
    status_.elapsed_ms = now_ms - started_ms_;
    if (used_ >= kFlushBytes || now_ms - last_flush_ms_ >= kFlushIntervalMs) {
        last_flush_ms_ = now_ms;
        if (!flush()) stop(LogError::WriteFailed);
    }
}

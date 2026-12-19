#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "ecu/can_profile.h"
#include "settings/app_config.h"
#include "logging/log_settings.h"
#include "logging/log_trigger.h"
#include "telemetry/composite_telemetry_view.h"
#include "ui/unit_presenter.h"

// Destination of log files (the SD card on the device, memory in tests).
class LogSink {
public:
    virtual ~LogSink() = default;
    virtual bool available() = 0;  // card mounted and writable
    // Creates the next log file and writes its name (e.g. "LOG00012.CSV").
    virtual bool open(char* name, std::size_t capacity) = 0;
    virtual bool write(const char* data, std::size_t length) = 0;
    virtual bool close() = 0;
    virtual uint64_t freeBytes() = 0;
};

enum class LogError : uint8_t {
    None,
    NoCard,
    OpenFailed,
    WriteFailed,
    NoParameters,
    OutOfMemory,
};

struct LoggerStatus {
    bool card = false;
    bool recording = false;
    bool manual = false;
    LogError error = LogError::None;
    uint32_t rows = 0U;
    uint32_t elapsed_ms = 0U;
    std::size_t columns = 0U;
    uint64_t free_bytes = 0U;
    std::array<char, 20> file{};
};

// CSV data logger: samples at 20 Hz while recording, buffers rows in PSRAM
// and hands them to the sink in blocks. Only logs to the sink (SD card).
class DataLogger {
public:
    static constexpr std::size_t kBufferBytes = 16384U;
    static constexpr std::size_t kFlushBytes = 8192U;
    static constexpr uint32_t kFlushIntervalMs = 1000U;
    static constexpr uint32_t kCardPollMs = 2000U;

    explicit DataLogger(LogSink* sink);
    ~DataLogger();
    DataLogger(const DataLogger&) = delete;
    DataLogger& operator=(const DataLogger&) = delete;

    const LogSettings& settings() const { return settings_; }
    void setSettings(const LogSettings& settings);
    // True once after setSettings(): the owner persists the settings.
    bool takeSettingsChanged();

    void requestStart() { trigger_.manualStart(); }
    void requestStop() { trigger_.manualStop(); }

    // `source` and `profile` define "all supported parameters" when the
    // settings use no custom selection.
    // A RaceChrono-enabled setup adds the GPS and lap channels.
    void service(const CompositeTelemetryView& view, const UnitSettings& units,
                 DataSource source, const CanProfile* profile, bool racechrono_enabled,
                 uint32_t now_ms);
    const LoggerStatus& status() const { return status_; }

private:
    bool start(const UnitSettings& units, DataSource source,
               const CanProfile* profile, bool racechrono_enabled, uint32_t now_ms);
    void stop(LogError error);
    bool flush();
    void releaseSession();

    LogSink* sink_ = nullptr;
    LogSettings settings_{};
    LogTrigger trigger_{};
    LoggerStatus status_{};
    UnitSettings units_{};
    bool settings_changed_ = false;
    uint32_t started_ms_ = 0U;
    uint32_t next_sample_ms_ = 0U;
    uint32_t last_flush_ms_ = 0U;
    uint32_t last_card_poll_ms_ = 0U;
    bool card_polled_ = false;
    // Allocated per session (PSRAM on the device), freed on stop.
    ParameterId* parameters_ = nullptr;
    char* buffer_ = nullptr;
    std::size_t used_ = 0U;
};

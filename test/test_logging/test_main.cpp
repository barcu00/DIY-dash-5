#include <cstring>
#include <string>

#include <unity.h>

// Production changes caught: auto start firing without a valid value or
// restarting right after a manual STOP, auto stop ignoring the delay or
// cutting a manual log, CSV columns or units drifting from the header,
// rows not at 20 Hz, a missing card or write error leaving the log
// "recording", and lost rows when the log is closed.

#include "logging/data_logger.h"
#include "logging/log_csv.h"
#include "logging/log_trigger.h"
#include "logging/log_parameters.h"
#include "racechrono/racechrono_channel_catalog.h"

namespace {
class MemorySink : public LogSink {
public:
    bool card = true;
    bool fail_writes = false;
    int opens = 0;
    int closes = 0;
    std::string data;
    bool available() override { return card; }
    bool open(char* name, std::size_t capacity) override {
        ++opens;
        std::snprintf(name, capacity, "LOG%05d.CSV", opens);
        data.clear();
        return card;
    }
    bool write(const char* chunk, std::size_t length) override {
        if (fail_writes) return false;
        data.append(chunk, length);
        return true;
    }
    bool close() override { ++closes; return true; }
    uint64_t freeBytes() override { return 1000000000ULL; }
};

SignalValue value(float v, bool valid = true) {
    SignalValue s;
    s.value = v;
    s.valid = valid;
    return s;
}

std::size_t countLines(const std::string& text) {
    std::size_t lines = 0U;
    for (char c : text) lines += c == '\n' ? 1U : 0U;
    return lines;
}

LogSettings rpmTrigger(uint16_t stop_delay_s = 5U) {
    LogSettings settings;
    settings.auto_start = true;
    settings.trigger = ParameterId::Rpm;
    settings.comparator = LogComparator::Above;
    settings.threshold_native = 1500.0f;
    settings.stop_delay_s = stop_delay_s;
    return settings;
}
}  // namespace

void test_auto_start_needs_a_valid_value_above_the_threshold() {
    LogTrigger trigger;
    const LogSettings settings = rpmTrigger();
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(3000, false), false, 0));
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(900), false, 10));
    TEST_ASSERT_EQUAL(LogCommand::Start, trigger.update(settings, value(1600), false, 20));
}

void test_auto_stop_waits_for_the_stop_delay() {
    LogTrigger trigger;
    const LogSettings settings = rpmTrigger(5U);
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(800), true, 1000));
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(800), true, 5999));
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(2000), true, 6000));
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(800), true, 7000));
    TEST_ASSERT_EQUAL(LogCommand::Stop, trigger.update(settings, value(800), true, 12000));
}

void test_manual_log_is_not_stopped_by_the_condition_and_stop_disarms_auto() {
    LogTrigger trigger;
    const LogSettings settings = rpmTrigger(5U);
    trigger.manualStart();
    TEST_ASSERT_EQUAL(LogCommand::Start, trigger.update(settings, value(800), false, 0));
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(800), true, 60000));
    trigger.manualStop();
    TEST_ASSERT_EQUAL(LogCommand::Stop, trigger.update(settings, value(3000), true, 60100));
    // Condition still true after the manual STOP: no immediate restart.
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(3000), false, 60200));
    TEST_ASSERT_EQUAL(LogCommand::None, trigger.update(settings, value(800), false, 60300));
    TEST_ASSERT_EQUAL(LogCommand::Start, trigger.update(settings, value(3000), false, 60400));
}

void test_below_comparator() {
    LogSettings settings = rpmTrigger();
    settings.comparator = LogComparator::Below;
    settings.threshold_native = 10.0f;
    TEST_ASSERT_TRUE(LogTrigger::conditionMet(settings, value(5)));
    TEST_ASSERT_FALSE(LogTrigger::conditionMet(settings, value(15)));
}

void test_csv_header_and_row_use_dash_units_and_empty_unavailable_values() {
    VehicleState state;
    RaceChronoTelemetry racechrono;
    const CompositeTelemetryView view(state, racechrono);
    state.set(ParameterId::Rpm, 6840.0f, 0U);
    state.set(ParameterId::OilTemperature, 100.0f, 0U);
    const ParameterId parameters[] = {ParameterId::Rpm, ParameterId::OilTemperature,
                                      ParameterId::Clt};
    UnitSettings units{};
    units.temperature = TemperatureUnit::Fahrenheit;
    char line[256];
    TEST_ASSERT_TRUE(writeLogHeader(line, sizeof(line), parameters, 3U, units) > 0U);
    TEST_ASSERT_EQUAL_STRING("Time [s],RPM [rpm],OIL TEMP [°F],COOLANT [°F]\n", line);
    TEST_ASSERT_TRUE(writeLogRow(line, sizeof(line), 12345U, parameters, 3U, view, units) > 0U);
    TEST_ASSERT_EQUAL_STRING("12.345,6840,212,\n", line);
    TEST_ASSERT_EQUAL_UINT32(0U, writeLogRow(line, 8U, 12345U, parameters, 3U, view, units));
}

void test_logger_records_at_20_hz_and_closes_the_file() {
    MemorySink sink;
    DataLogger logger(&sink);
    VehicleState state;
    RaceChronoTelemetry racechrono;
    const CompositeTelemetryView view(state, racechrono);
    LogSettings settings;
    settings.custom_selection = true;
    settings.setSelected(ParameterId::Rpm, true);
    settings.setSelected(ParameterId::Speed, true);
    logger.setSettings(settings);
    TEST_ASSERT_TRUE(logger.takeSettingsChanged());
    TEST_ASSERT_FALSE(logger.takeSettingsChanged());
    const UnitSettings units{};

    logger.requestStart();
    for (uint32_t t = 0U; t <= 1000U; t += 10U) {
        state.set(ParameterId::Rpm, 3000.0f + t, t);
        logger.service(view, units, DataSource::Demo, nullptr, false, t);
    }
    TEST_ASSERT_TRUE(logger.status().recording);
    TEST_ASSERT_TRUE(logger.status().manual);
    TEST_ASSERT_EQUAL_UINT32(2U, logger.status().columns);
    TEST_ASSERT_EQUAL_UINT32(21U, logger.status().rows);  // 0, 50 .. 1000 ms
    logger.requestStop();
    logger.service(view, units, DataSource::Demo, nullptr, false, 1010U);
    TEST_ASSERT_FALSE(logger.status().recording);
    TEST_ASSERT_EQUAL(1, sink.closes);
    TEST_ASSERT_EQUAL_UINT32(22U, countLines(sink.data));  // header + 21 rows
    TEST_ASSERT_EQUAL(0, std::strncmp(sink.data.c_str(), "Time [s],RPM [rpm],SPEED [km/h]\n", 32));
    TEST_ASSERT_EQUAL_STRING("LOG00001.CSV", logger.status().file.data());
}

void test_logger_reports_missing_card_and_write_errors() {
    MemorySink sink;
    sink.card = false;
    DataLogger logger(&sink);
    VehicleState state;
    RaceChronoTelemetry racechrono;
    const CompositeTelemetryView view(state, racechrono);
    const UnitSettings units{};
    logger.requestStart();
    logger.service(view, units, DataSource::Demo, nullptr, false, 0U);
    TEST_ASSERT_FALSE(logger.status().recording);
    TEST_ASSERT_EQUAL(LogError::NoCard, logger.status().error);

    sink.card = true;
    logger.requestStart();
    logger.service(view, units, DataSource::Demo, nullptr, false, 3000U);
    TEST_ASSERT_TRUE(logger.status().recording);
    sink.fail_writes = true;
    for (uint32_t t = 3000U; t <= 5000U; t += 50U)
        logger.service(view, units, DataSource::Demo, nullptr, false, t);
    TEST_ASSERT_FALSE(logger.status().recording);
    TEST_ASSERT_EQUAL(LogError::WriteFailed, logger.status().error);
}

void test_settings_normalize_repairs_fields_and_rejects_other_versions() {
    LogSettings settings;
    settings.stop_delay_s = 7U;
    settings.trigger = static_cast<ParameterId>(250);
    TEST_ASSERT_TRUE(settings.normalize());
    TEST_ASSERT_EQUAL_UINT16(30U, settings.stop_delay_s);
    TEST_ASSERT_EQUAL(ParameterId::Rpm, settings.trigger);
    settings.version = 99U;
    TEST_ASSERT_FALSE(settings.normalize());
}

void test_available_list_orders_engine_racechrono_and_odometer() {
    const LogParameterList without = LogParameterList::build(DataSource::Demo, nullptr, false);
    const LogParameterList with = LogParameterList::build(DataSource::Demo, nullptr, true);
    TEST_ASSERT_TRUE(without.countOf(LogSource::Engine) > 0U);
    TEST_ASSERT_EQUAL_UINT32(0U, without.countOf(LogSource::RaceChrono));
    TEST_ASSERT_TRUE(with.countOf(LogSource::RaceChrono) > 0U);
    TEST_ASSERT_TRUE(without.countOf(LogSource::Odometer) > 0U);
    TEST_ASSERT_EQUAL(LogSource::Engine, with.sourceOf(with.at(0)));
    TEST_ASSERT_EQUAL(LogSource::Odometer, with.sourceOf(with.at(with.count() - 1U)));
    TEST_ASSERT_EQUAL_STRING("DEMO", with.tagOf(ParameterId::Rpm));
    TEST_ASSERT_EQUAL_STRING("ODO", with.tagOf(ParameterId::Odometer));
    TEST_ASSERT_EQUAL_STRING("N/A", without.tagOf(ParameterId::RcLapTime));
    for (std::size_t i = 0U; i < with.count(); ++i)
        TEST_ASSERT_FALSE(with.sourceOf(with.at(i)) == LogSource::Engine && isRaceChronoParameter(with.at(i)));
}

void test_manual_selection_logs_unavailable_parameters_as_empty_columns() {
    MemorySink sink;
    DataLogger logger(&sink);
    VehicleState state;
    RaceChronoTelemetry racechrono;
    const CompositeTelemetryView view(state, racechrono);
    LogSettings settings;
    settings.custom_selection = true;
    settings.setSelected(ParameterId::RcLapTime, true);  // RaceChrono off: not provided
    settings.setSelected(ParameterId::Rpm, true);
    logger.setSettings(settings);
    const UnitSettings units{};
    state.set(ParameterId::Rpm, 3000.0f, 0U);
    logger.requestStart();
    logger.service(view, units, DataSource::Demo, nullptr, false, 0U);
    logger.requestStop();
    logger.service(view, units, DataSource::Demo, nullptr, false, 10U);
    TEST_ASSERT_EQUAL_UINT32(2U, logger.status().columns);
    // Available columns first, the unavailable one last and empty.
    TEST_ASSERT_EQUAL(0, std::strncmp(sink.data.c_str(), "Time [s],RPM [rpm],LAP TIME", 27));
    TEST_ASSERT_NOT_NULL(std::strstr(sink.data.c_str(), "\n0.000,3000,\n"));
}

void test_combined_conditions() {
    LogTrigger trigger;
    LogSettings s;
    s.auto_start=true;
    s.combine=LogSettings::Combine::All;
    const SignalValue high{2000.0f,0,true}, hot{90.0f,0,true};
    TEST_ASSERT_TRUE(trigger.update(s,high,false,0,{}) == LogCommand::None);
    TEST_ASSERT_TRUE(trigger.update(s,high,false,1,hot) == LogCommand::Start);
    TEST_ASSERT_TRUE(trigger.update(s,high,true,2,{}) == LogCommand::None);
    TEST_ASSERT_TRUE(trigger.update(s,high,true,30002,{}) == LogCommand::Stop);
    s.combine=LogSettings::Combine::Any;
    TEST_ASSERT_TRUE(trigger.update(s,{},false,30003,hot) == LogCommand::Start);
    TEST_ASSERT_TRUE(trigger.update(s,high,false,30004,{}) == LogCommand::Start);
    TEST_ASSERT_TRUE(trigger.update(s,{},false,30005,{}) == LogCommand::None);
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_combined_conditions);
    RUN_TEST(test_available_list_orders_engine_racechrono_and_odometer);
    RUN_TEST(test_manual_selection_logs_unavailable_parameters_as_empty_columns);
    RUN_TEST(test_auto_start_needs_a_valid_value_above_the_threshold);
    RUN_TEST(test_auto_stop_waits_for_the_stop_delay);
    RUN_TEST(test_manual_log_is_not_stopped_by_the_condition_and_stop_disarms_auto);
    RUN_TEST(test_below_comparator);
    RUN_TEST(test_csv_header_and_row_use_dash_units_and_empty_unavailable_values);
    RUN_TEST(test_logger_records_at_20_hz_and_closes_the_file);
    RUN_TEST(test_logger_reports_missing_card_and_write_errors);
    RUN_TEST(test_settings_normalize_repairs_fields_and_rejects_other_versions);
    return UNITY_END();
}

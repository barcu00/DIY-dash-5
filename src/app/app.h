#pragma once

#include "alarms/alarm_manager.h"
#include "board/board_display.h"
#include "can/can_driver.h"
#include "ecu/can_pair.h"
#include "ecu/can_monitor.h"
#include "config/dashboard_config.h"
#include "ecu/ecu_can_decoder.h"
#include "ecu/uds_poller.h"
#include "telemetry/telemetry_manager.h"
#include "ui/ui.h"
#include "ui/frame_scheduler.h"
#include "settings/app_config.h"
#include "settings/config_repository.h"
#include "settings/nvs_config_backend.h"
#include "alarms/tile_warning_engine.h"
#include "alarms/buzzer_model.h"
#include "alarms/buzzer_test_pulse.h"
#include "racechrono/racechrono_ble_transport.h"
#include "racechrono/racechrono_runtime.h"
#include "odometer/odometer_model.h"
#include "settings/nvs_odometer_store.h"
#include "logging/data_logger.h"
#include "ecu/custom_profile.h"

class SdLogSink;
#if defined(DIY_DASH_WIFI)
class ConfigPortal;
#endif

class App {
public:
    bool begin();
    void loop();

private:
    void applyRuntimeConfig(uint32_t now_ms, bool configure_engine = true);
    UiRuntimeStatus runtimeStatus(uint32_t now_ms) const;
    [[gnu::noinline]] void serviceConfigCommit(uint32_t now_ms);
    void beginOdometer(uint32_t now_ms);
    void serviceOdometer(uint32_t now_ms);
    void beginLogging();
    // Start screen image from the TF card, shown while the dash starts.
    void showSplash();
    void releaseSplash();
    lv_obj_t* splash_screen_ = nullptr;
    uint8_t* splash_pixels_ = nullptr;
    lv_img_dsc_t splash_image_{};
    void serviceLogging(uint32_t now_ms);
    CompositeTelemetryView telemetryView() const;

    BoardDisplay board_;
    CanDriver can_;
    CanPair* pair_ = nullptr;
    CanMonitor* monitor_ = nullptr;
    uint32_t monitor_ms_ = 0;
    EcuCanDecoder decoder_{nullptr, 0U};
    UdsPoller uds_;
    UdsPollState uds_reported_ = UdsPollState::Disabled;
    TelemetryManager telemetry_{decoder_, DashboardConfig::kCanTimeoutMs};
    RaceChronoBleTransport racechrono_transport_{};
    RaceChronoRuntime racechrono_runtime_{racechrono_transport_};
    NvsConfigBackend config_backend_{};
    ConfigRepository config_repository_{config_backend_};
    AppConfig config_{};  // filled by ConfigRepository::load() in begin()
    TileWarningEngine warnings_{};
    BuzzerModel buzzer_{};
    BuzzerTestPulse buzzer_test_{};
    Ui ui_;
    FrameScheduler frame_scheduler_{};
    OdometerModel odometer_{};
    NvsOdometerStore odometer_store_{};
    bool odometer_storage_ready_ = false;
    // Created in PSRAM in begin(): only the pointers cost internal RAM.
    SdLogSink* sd_card_ = nullptr;
    DataLogger* logger_ = nullptr;
    // CUSTOM CAN profile (PSRAM): definition and the decoder view built
    // from it. Two views so the decoder never sees one being rebuilt.
    CustomCanProfile* custom_profile_ = nullptr;
    CustomProfileRuntime* custom_runtime_ = nullptr;
    void loadCustomProfile();
    bool applyCustomProfile(const CustomCanProfile& profile, uint32_t now_ms);
#if defined(DIY_DASH_WIFI)
    ConfigPortal* portal_ = nullptr;
    uint32_t config_refresh_ms_ = 0U;
    bool web_config_changed_ = false;
    void applyWebChange(uint32_t now_ms);
    void serviceConfigMode(uint32_t now_ms);
    bool configActive() const;
#endif
    uint32_t odometer_load_retry_ms_ = 0U;
    bool ready_ = false;
};

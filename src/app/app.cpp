#include "app.h"

#include <Arduino.h>
#include <cstring>

#include "ecu/can_profile_registry.h"
#include "logging/large_alloc.h"
#include "odometer/distance_source.h"
#include "settings/nvs_custom_profile_store.h"
#include "settings/nvs_log_settings_store.h"
#include "settings/web_config_transaction.h"
#include "settings/nvs_web_transaction_store.h"
#include "storage/sd_log_sink.h"
#include "storage/splash_image.h"

#include <cstdio>
#include <unistd.h>
#if defined(DIY_DASH_WIFI)
#include "net/config_portal.h"
#endif

#if defined(DIY_DASH_WIFI)
namespace {
class AppWebConfigStore final : public WebConfigTransactionStore {
public:
    AppWebConfigStore(ConfigRepository& repository, AppConfig& runtime)
        : repository_(repository), runtime_(runtime) {}

    bool saveCustom(const CustomCanProfile& value) override {
        return NvsCustomProfileStore{}.save(value);
    }
    bool eraseCustom() override { return NvsCustomProfileStore{}.erase(); }
    bool saveLogging(const LogSettings& value) override {
        return NvsLogSettingsStore{}.save(value);
    }
    bool eraseLogging() override { return NvsLogSettingsStore{}.erase(); }
    bool saveConfig(const AppConfig& value) override {
        return repository_.saveCandidate(value, runtime_);
    }

private:
    ConfigRepository& repository_;
    AppConfig& runtime_;
};
}  // namespace
#endif

bool App::begin() {
    // Complete a Web CONFIG transaction interrupted by power loss before
    // loading any of its individual records.
    if (WebConfigJournal* journal = createLarge<WebConfigJournal>()) {
        NvsWebTransactionStore transaction_store;
        if (transaction_store.load(*journal)) {
            bool recovered = NvsLogSettingsStore{}.save(journal->logging);
            if (journal->touches_custom)
                recovered = NvsCustomProfileStore{}.save(journal->custom) && recovered;
            AppConfig* verified = createLarge<AppConfig>();
            recovered = verified != nullptr &&
                        config_repository_.saveCandidate(journal->config, *verified) && recovered;
            destroyLarge(verified);
            if (recovered) (void)transaction_store.clear();
            Serial.printf("[WIFI] pending settings transaction %s\n",
                          recovered ? "recovered" : "recovery failed");
        }
        destroyLarge(journal);
    }
    config_repository_.load(config_);
    if (!board_.begin()) {
        Serial.println("[DIY Dash] FATAL: display subsystem unavailable");
        return false;
    }
    if (!racechrono_transport_.begin())
        Serial.println("[DIY Dash] WARNING: RaceChrono BLE initialization failed");

    const uint32_t now = millis();
    loadCustomProfile();
    pair_ = createLarge<CanPair>();
    monitor_ = createLarge<CanMonitor>();
    if (!pair_ || !monitor_) return false;
    telemetry_.attach(pair_);
    applyRuntimeConfig(now);
    racechrono_runtime_.service(now);

    if (!board_.lock()) {
        Serial.println("[DIY Dash] FATAL: cannot lock LVGL");
        return false;
    }

    beginOdometer(now);
    beginLogging();
    showSplash();
    ui_.setOdometer(&odometer_);
    ui_.setLogger(logger_);
    ui_.setCustomProfile(custom_profile_);
    ui_.begin(config_, board_);
    releaseSplash();
    telemetry_.update(now);
    const UiRuntimeStatus status = runtimeStatus(now);
    const CompositeTelemetryView combined = telemetryView();
    warnings_.evaluate(config_, combined, now);
    ui_.update(combined, board_.diagnostics(), status, config_, warnings_);
    ui_.updateShiftLight(telemetry_.state(), now, config_.shift);
    board_.unlock();

    if (!board_.beginBuzzer())
        Serial.println("[DIY Dash] WARNING: DO0 buzzer initialization failed");
    buzzer_.begin(millis());
    ready_ = true;
    frame_scheduler_.reset(now);
    Serial.println("[DIY Dash] UI ready - DASH / TRACK / SETTINGS");
    return true;
}

void App::loop() {
    if (!ready_) {
        delay(250);
        return;
    }

    const uint32_t now = millis();
    serviceConfigCommit(now);
    if (const CustomCanProfile* edited = ui_.takeCustomProfileSave()) {
        const bool saved = applyCustomProfile(*edited, now);
        if (board_.lock()) {
            ui_.completeCustomProfileSave(saved);
            board_.unlock();
        }
    }
#if defined(DIY_DASH_WIFI)
    serviceConfigMode(now);
#endif
    if (ui_.takeRaceChronoRestart()) racechrono_runtime_.restart(now);
    CanFrame frame;
    // Drain enough per pass to keep up with ~2 kfps buses while a render
    // pass (VSYNC wait) holds the loop for tens of milliseconds.
    for (uint16_t drained = 0U;
         drained < DashboardConfig::kCanDrainPerLoop && can_.poll(frame);
         ++drained) {
        if (uds_.accept(frame, now)) {
            const uint8_t* data = nullptr;
            std::size_t length = 0U;
            const bool decoded = uds_.takeData(data, length) && telemetry_.acceptPayload(data, length, now);
            monitor_->observe(frame, decoded ? 2 : 3, now);
            continue;
        }
        telemetry_.accept(frame, now);
        monitor_->observe(frame, telemetry_.lastMatch(), now);
    }
    uds_.service(now);
    if (uds_.status().state != uds_reported_) {
        uds_reported_ = uds_.status().state;
        static const char* const kNames[] = {"off", "session", "clear", "define", "polling", "retry"};
        Serial.printf("[DIY Dash] ECU polling: %s (answers %u, failures %u, NRC 0x%02X)\n",
                      kNames[static_cast<uint8_t>(uds_reported_)],
                      static_cast<unsigned>(uds_.status().responses),
                      static_cast<unsigned>(uds_.status().failures),
                      static_cast<unsigned>(uds_.status().last_negative));
    }
    racechrono_runtime_.service(now);
    telemetry_.update(now);
    if (now - monitor_ms_ >= 500U) {
        monitor_ms_ = now;
#if defined(DIY_DASH_WIFI)
        if (configActive()) portal_->setMonitor(*monitor_, *pair_, now);
#endif
    }
    serviceOdometer(now);
    serviceLogging(now);

    if (frame_scheduler_.takeShift(now)) {
        const CompositeTelemetryView combined = telemetryView();
        warnings_.evaluate(config_, combined, now);
        if (board_.lock()) {
            ui_.updateShiftLight(telemetry_.state(), now, config_.shift);
            board_.unlock();
        }
    }

    if (frame_scheduler_.takeRender(now)) {
        if (board_.lock()) {
            board_.incrementUiUpdates();
            const UiRuntimeStatus status = runtimeStatus(now);
            const CompositeTelemetryView combined = telemetryView();
            ui_.update(combined, board_.diagnostics(), status, config_, warnings_);
            board_.unlock();
        }
    }

    board_.service();
    if (board_.lock(10)) {
        const uint32_t buzzer_now=millis();
        if(ui_.takeWarningTest())buzzer_test_.request(buzzer_now);
        const bool real_alarm=buzzer_.update(buzzer_now,config_.warning_sound_enabled,
                                           warnings_.nextModal().has_value());
        const bool test=buzzer_test_.update(buzzer_now,config_.warning_sound_enabled);
        board_.setBuzzer(real_alarm || test);
        board_.unlock();
    }
    delay(2);
}

// Kept out of loop() so its locals do not sit on the stack underneath the
// LVGL call chain. The request is read in place from the UI commit model
// (no 7 KB copy) and only the engine-relevant fields of the previous
// configuration are remembered.
void App::serviceConfigCommit(uint32_t now_ms) {
    const ConfigCommitRequest* commit = ui_.takeConfigCommit();
    if (commit == nullptr) return;
    const DataSource previous_source = config_.data_source;
    const auto previous_profile = config_.can.profile_id;
    const uint32_t previous_bitrate = config_.can.bitrate;
    const uint32_t previous_timeout = config_.can.timeout_ms;
    const auto previous_bus = config_.bus;
    const auto previous_mapping = config_.mapping;
    const bool previous_ack = config_.can_ack;
    const bool reconfigure = commit->reconfigure_runtime;
    const uint32_t revision = commit->revision;
    const bool saved = commit->kind == ConfigCommitKind::FactoryReset
                           ? config_repository_.reset(config_)
                           : !busError(commit->candidate) && config_repository_.saveCandidate(
                                 commit->candidate, config_);
    if (saved && reconfigure) {
        const bool configure_engine =
            previous_source != config_.data_source ||
            previous_profile != config_.can.profile_id ||
            std::memcmp(&previous_bus, &config_.bus, sizeof(previous_bus)) != 0 ||
            previous_bitrate != config_.can.bitrate ||
            previous_timeout != config_.can.timeout_ms ||
            previous_ack != config_.can_ack ||
            std::memcmp(&previous_mapping, &config_.mapping, sizeof(previous_mapping)) != 0;
        applyRuntimeConfig(now_ms, configure_engine);
    }
    if (board_.lock()) {
        ui_.completeConfigCommit(revision, saved);
        board_.unlock();
    }
}

CompositeTelemetryView App::telemetryView() const {
    return CompositeTelemetryView(telemetry_.state(),
                                  racechrono_runtime_.telemetry(), &odometer_, &pair_->chassis, &pair_->ecu);
}

void App::beginOdometer(uint32_t now_ms) {
    OdometerRecord record{};
    const OdometerLoadResult result = odometer_store_.load(record);
    if (result == OdometerLoadResult::Loaded) odometer_.restore(record, now_ms);
    odometer_storage_ready_ = result != OdometerLoadResult::Unavailable;
    odometer_load_retry_ms_ = now_ms + OdometerModel::kRetryAfterFailureMs;
    Serial.printf("[ODO] %s, %.1f km\n",
                  result == OdometerLoadResult::Loaded ? "loaded"
                  : result == OdometerLoadResult::Empty ? "new"
                  : result == OdometerLoadResult::Corrupt ? "corrupt record, reset"
                                                          : "storage unavailable",
                  odometer_.odometerKm());
}

void App::showSplash() {
    if (sd_card_ == nullptr) return;
    const uint32_t start = millis();
    while (!sd_card_->available() && millis() - start < 1500U) delay(20);  // card mounts in its task
    if (!sd_card_->available()) return;
    // Power may have been lost between moving the previous image aside and
    // promoting the new upload. Recover the known-good copy on next boot.
    if (access(SplashImage::kPath, F_OK) != 0 &&
        access(SplashImage::kBackupPath, F_OK) == 0) {
        (void)std::rename(SplashImage::kBackupPath, SplashImage::kPath);
    }
    FILE* file = std::fopen(SplashImage::kPath, "rb");
    if (file == nullptr) return;
    uint8_t header[SplashImage::kHeaderBytes] = {};
    bool ok = std::fread(header, 1U, sizeof(header), file) == sizeof(header) &&
              SplashImage::validHeader(header);
    if (ok) {
        splash_pixels_ = static_cast<uint8_t*>(allocateLarge(SplashImage::kPixelBytes));
        ok = splash_pixels_ != nullptr &&
             std::fread(splash_pixels_, 1U, SplashImage::kPixelBytes, file) == SplashImage::kPixelBytes;
    }
    std::fclose(file);
    if (!ok) {
        releaseLarge(splash_pixels_);
        splash_pixels_ = nullptr;
        if (access(SplashImage::kBackupPath, F_OK) == 0) {
            std::remove(SplashImage::kPath);
            if (std::rename(SplashImage::kBackupPath, SplashImage::kPath) == 0) {
                showSplash();
                return;
            }
        }
        Serial.println("[DIY Dash] start image on the card is not valid");
        return;
    }
    splash_image_ = lv_img_dsc_t{};
    splash_image_.header.cf = LV_IMG_CF_TRUE_COLOR;
    splash_image_.header.w = SplashImage::kWidth;
    splash_image_.header.h = SplashImage::kHeight;
    splash_image_.data_size = SplashImage::kPixelBytes;
    splash_image_.data = splash_pixels_;
    splash_screen_ = lv_obj_create(nullptr);
    lv_obj_set_style_bg_color(splash_screen_, lv_color_black(), 0);
    lv_obj_set_style_pad_all(splash_screen_, 0, 0);
    lv_obj_set_style_border_width(splash_screen_, 0, 0);
    lv_obj_t* image = lv_img_create(splash_screen_);
    lv_img_set_src(image, &splash_image_);
    lv_obj_set_pos(image, 0, 0);
    lv_scr_load(splash_screen_);
    lv_refr_now(nullptr);
    delay(SplashImage::kShowMs);
}

void App::releaseSplash() {
    if (splash_screen_ == nullptr) return;
    lv_img_cache_invalidate_src(&splash_image_);
    lv_obj_del(splash_screen_);
    splash_screen_ = nullptr;
    releaseLarge(splash_pixels_);
    splash_pixels_ = nullptr;
}

void App::loadCustomProfile() {
    custom_profile_ = createLarge<CustomCanProfile>();
    if (custom_profile_ == nullptr) return;
    if (!NvsCustomProfileStore{}.load(*custom_profile_)) return;  // none yet
    custom_runtime_ = createLarge<CustomProfileRuntime>();
    if (custom_runtime_ != nullptr && custom_runtime_->build(*custom_profile_))
        CanProfileRegistry::setCustom(&custom_runtime_->profile());
}

// Saves a new CUSTOM definition and switches the decoder to it at once.
bool App::applyCustomProfile(const CustomCanProfile& profile, uint32_t now_ms) {
    if (custom_profile_ == nullptr || !validateCustomProfile(profile, nullptr, 0U)) return false;
    CustomProfileRuntime* next = createLarge<CustomProfileRuntime>();
    if (next == nullptr || !next->build(profile) ||
        (!std::strcmp(config_.can.profile_id.data(),"custom") && busError(config_, &next->profile())) ||
        !NvsCustomProfileStore{}.save(profile)) {
        destroyLarge(next);
        return false;
    }
    *custom_profile_ = profile;
    CanProfileRegistry::setCustom(&next->profile());
    applyRuntimeConfig(now_ms, true);  // the decoder now points at `next`
    destroyLarge(custom_runtime_);
    custom_runtime_ = next;
    return true;
}

void App::beginLogging() {
    if (!board_.enableSdCard())
        Serial.println("[LOG] WARNING: TF card select (EXIO4) failed");
    sd_card_ = createLarge<SdLogSink>();
    if (sd_card_ == nullptr || !sd_card_->begin()) {
        Serial.println("[LOG] WARNING: SD card task unavailable, logging disabled");
        return;
    }
    logger_ = createLarge<DataLogger>(sd_card_);
    if (logger_ == nullptr) return;
    LogSettings settings{};
    if (NvsLogSettingsStore{}.load(settings)) logger_->setSettings(settings);
    (void)logger_->takeSettingsChanged();
}

void App::serviceLogging(uint32_t now_ms) {
    if (logger_ == nullptr) return;
#if defined(DIY_DASH_WIFI)
    if (configActive()) return;  // the web page reads the card
#endif
    const CompositeTelemetryView view = telemetryView();
    logger_->service(view, config_.units, config_.data_source, decoder_.profile(),
                     config_.racechrono.enabled, now_ms);
    if (logger_->takeSettingsChanged()) NvsLogSettingsStore{}.save(logger_->settings());
}

#if defined(DIY_DASH_WIFI)
bool App::configActive() const { return portal_ != nullptr && portal_->active(); }

// Settings sent from the web page: saved through the same repository path
// as the touch screen, applied to the engine, shown on EXIT CONFIG.
void App::applyWebChange(uint32_t now_ms) {
    if (!configActive()) return;
    LogSettings logging{};
    const CustomCanProfile* custom = nullptr;
    const AppConfig* candidate = portal_->takeChange(logging, custom);
    if (candidate == nullptr) return;
    WebConfigRollbackState* previous = createLarge<WebConfigRollbackState>();
    if (previous == nullptr) {
        portal_->completeChange(false);
        return;
    }
    previous->config = config_;
    previous->has_logging = NvsLogSettingsStore{}.load(previous->logging);
    previous->has_custom = NvsCustomProfileStore{}.load(previous->custom);

    // Build the decoder view before touching NVS. It becomes visible only
    // after all three records have been persisted successfully.
    CustomProfileRuntime* next_custom = nullptr;
    bool ready = true;
    if (custom != nullptr) {
        next_custom = createLarge<CustomProfileRuntime>();
        ready = custom_profile_ != nullptr && next_custom != nullptr &&
                validateCustomProfile(*custom, nullptr, 0U) && next_custom->build(*custom);
    }
    AppWebConfigStore store(config_repository_, config_);
    NvsWebTransactionStore journal;
    ready = ready && journal.save(*candidate, logging, custom);
    const WebConfigTransactionResult transaction = ready
        ? commitWebConfigTransaction(store, *candidate, logging, custom, *previous)
        : WebConfigTransactionResult{};
    const bool saved = transaction.saved;
    if (saved) {
        if (custom != nullptr) {
            *custom_profile_ = *custom;
            CanProfileRegistry::setCustom(&next_custom->profile());
            destroyLarge(custom_runtime_);
            custom_runtime_ = next_custom;
            next_custom = nullptr;
        }
        applyRuntimeConfig(now_ms, true);
        racechrono_runtime_.setEnabled(false, now_ms);  // BLE stays off in CONFIG
        if (logger_ != nullptr) {
            logger_->setSettings(logging);
            (void)logger_->takeSettingsChanged();  // already persisted by the transaction
        }
        web_config_changed_ = true;
    }
    destroyLarge(next_custom);
    if (transaction.saved || transaction.rollback_complete) (void)journal.clear();
    destroyLarge(previous);
    if (!transaction.rollback_complete)
        Serial.println("[WIFI] CRITICAL: settings rollback incomplete");
    racechrono_runtime_.setEnabled(false, now_ms);  // BLE stays off in CONFIG
    portal_->completeChange(saved);
    portal_->setSnapshot(config_, logger_ != nullptr ? logger_->settings() : LogSettings{},
                                 custom_runtime_ != nullptr ? custom_profile_ : nullptr);
    Serial.printf("[WIFI] web settings %s\n", saved ? "saved" : "NOT saved");
}

// CONFIG mode pauses the dash: RaceChrono BLE and logging stop so that
// Wi-Fi gets the internal RAM, and everything returns on EXIT CONFIG.
void App::serviceConfigMode(uint32_t now_ms) {
    if (ui_.takeConfigModeRequest() && !configActive()) {
        if (logger_ != nullptr && logger_->status().recording) {
            logger_->requestStop();
            serviceLogging(now_ms);
        }
        racechrono_runtime_.setEnabled(false, now_ms);
        if (portal_ == nullptr) portal_ = createLarge<ConfigPortal>();
        const bool started = portal_ != nullptr && portal_->start();
        if (started) {
            portal_->setSnapshot(config_, logger_ != nullptr ? logger_->settings() : LogSettings{},
                                 custom_runtime_ != nullptr ? custom_profile_ : nullptr);
            web_config_changed_ = false;
        }
        Serial.printf("[WIFI] CONFIG %s, internal RAM free=%u\n", started ? "started" : "FAILED",
                      static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
        if (board_.lock()) {
            if (started)
                ui_.showConfigScreen(portal_->info().ssid.data(), portal_->info().password.data(),
                                     portal_->info().address.data());
            else
                ui_.showConfigFailed();
            board_.unlock();
        }
        if (!started) racechrono_runtime_.setEnabled(config_.racechrono.enabled, now_ms);
        config_refresh_ms_ = now_ms;
    }
    applyWebChange(now_ms);
    if (ui_.takeConfigModeExit()) {
        if (portal_ != nullptr) portal_->stop();
        racechrono_runtime_.setEnabled(config_.racechrono.enabled, now_ms);
        if (board_.lock()) {
            if (web_config_changed_) ui_.configReplaced();
            ui_.closeConfigScreen();
            board_.unlock();
        }
        web_config_changed_ = false;
        Serial.printf("[WIFI] CONFIG closed, internal RAM free=%u\n",
                      static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    }
    if (configActive() && now_ms - config_refresh_ms_ >= 1000U) {
        config_refresh_ms_ = now_ms;
        if (board_.lock(10)) {
            ui_.updateConfigScreen(portal_->clients());
            board_.unlock();
        }
    }
}
#endif

void App::serviceOdometer(uint32_t now_ms) {
    const CompositeTelemetryView view = telemetryView();
    odometer_.integrate(selectDistanceSpeed(odometer_.settings(), view,
                                            telemetry_.demoActive()),
                        now_ms);
    if (!odometer_storage_ready_) {
        // Never overwrite a record we could not read; retry the load and
        // merge the distance driven since boot once storage is back.
        if (static_cast<int32_t>(now_ms - odometer_load_retry_ms_) < 0) return;
        odometer_load_retry_ms_ = now_ms + OdometerModel::kRetryAfterFailureMs;
        OdometerRecord record{};
        const OdometerLoadResult result = odometer_store_.load(record);
        if (result == OdometerLoadResult::Unavailable) return;
        if (result == OdometerLoadResult::Loaded) odometer_.mergeStored(record, now_ms);
        odometer_storage_ready_ = true;
    }
    if (!odometer_.persistDue(now_ms)) return;
    if (odometer_store_.save(odometer_.record())) odometer_.markPersisted(now_ms);
    else odometer_.persistFailed(now_ms);
}

void App::applyRuntimeConfig(uint32_t now_ms, bool configure_engine) {
    racechrono_runtime_.setEnabled(config_.racechrono.enabled, now_ms);
    if (!configure_engine) return;
    uds_.select(nullptr, nullptr, now_ms);
    can_.stop();
    const char* error = pair_->configure(config_);
    if (error) Serial.printf("[CAN] %s\n", error);
    monitor_->used = monitor_->total = monitor_->overflow = 0;
    const CanProfile* selected = pair_->profile();
    // Diagnostic polling profiles must transmit (normal mode, TX queue).
    const UdsPollSpec* uds = selected != nullptr ? selected->uds : nullptr;
    telemetry_.selectProfile(selected, now_ms);
    // The pair applies the ECU offset independently of chassis addresses.
    telemetry_.setCanTimeout(config_.can.timeout_ms);
    telemetry_.selectSource(config_.data_source, now_ms);
    const bool can_ready = !error && config_.data_source == DataSource::Can
                               ? can_.begin(config_.can.bitrate, config_.can_ack,
                                            uds != nullptr)
                               : false;
    if (can_ready && uds != nullptr) uds_.select(uds, &can_, now_ms);
    telemetry_.setCanInitialized(can_ready, now_ms);
    const CanProfile* profile = decoder_.profile();
    ui_.setDataContext(config_.data_source, profile);
    Serial.printf("[DIY Dash] Source: %s; profile: %s; CAN %s: %s; %u bit/s\n",
                  config_.data_source == DataSource::Can ? "CAN" : "DEMO",
                  profile == nullptr ? "none" : profile->id,
                  uds != nullptr ? "ECU polling" : config_.can_ack ? "ACK" : "listen-only",
                  can_ready ? "READY" : "INACTIVE",
                  static_cast<unsigned>(config_.can.bitrate));
}

UiRuntimeStatus App::runtimeStatus(uint32_t now_ms) const {
    UiRuntimeStatus status;
    status.monitor = monitor_;
    status.can_status = telemetry_.canStatus();
    status.demo_active = telemetry_.demoActive();
    status.can_bitrate = config_.can.bitrate;
    status.can_timeout_ms = config_.can.timeout_ms;
    status.decoder_mappings = telemetry_.mappingCount();
    status.received_frames = can_.receivedFrames();
    status.rejected_frames = can_.rejectedFrames();
    const CanHealth health = can_.health();
    status.can_dropped_frames = health.dropped_frames;
    status.can_bus_errors = health.bus_errors;
    status.can_error_passive = health.error_passive;
    status.can_mode = uds_.active() ? "ECU polling"
                      : config_.can_ack ? "ACK" : "receive-only";
    status.ecu_answers = uds_.status().responses;
    status.ecu_failures = uds_.status().failures;
    status.racechrono_connection = racechrono_runtime_.state();
    status.racechrono = racechrono_runtime_.status(now_ms);
    return status;
}

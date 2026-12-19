#pragma once

#include <array>
#include <cstdint>

#include <esp_http_server.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

#include "net/config_json.h"
#include "ecu/can_pair.h"
#include "ecu/can_monitor.h"

#include "ecu/custom_profile.h"
#include "logging/log_settings.h"
#include "settings/app_config.h"

// Wi-Fi access point and web page for configuration and log download.
// Started only in CONFIG mode (the dash is paused, RaceChrono BLE and
// logging are stopped) and fully shut down on exit to free internal RAM.
// Built only where DIY_DASH_WIFI is defined (5 inch board for now).
//
// The HTTP server runs in its own task. It reads a snapshot of the
// configuration and hands changes to the main loop through a mailbox; the
// loop saves them with the normal ConfigRepository path.
class ConfigPortal {
public:
    struct Info {
        std::array<char, 24> ssid{};
        std::array<char, 12> password{};
        std::array<char, 16> address{};
    };

    bool start();
    void stop();
    void setMonitor(const CanMonitor& m, const CanPair& pair, uint32_t now);
    bool active() const { return server_ != nullptr; }
    unsigned clients() const;
    const Info& info() const { return info_; }

    // Main loop side.
    // `custom` may be nullptr (no CUSTOM profile defined yet).
    void setSnapshot(const AppConfig& config, const LogSettings& logging,
                     const CustomCanProfile* custom);
    // Returns the candidate the page sent, or nullptr. `custom` is set when
    // the page also sent a CUSTOM profile. Must be answered with
    // completeChange().
    const AppConfig* takeChange(LogSettings& logging, const CustomCanProfile*& custom);
    void completeChange(bool saved);

private:
    bool loadCredentials();
    bool submit(const AppConfig& candidate, const LogSettings& logging,
                const CustomCanProfile* custom);
    esp_err_t applyDocument(httpd_req_t* request, JsonDocument& document);
    void writeSnapshot(JsonDocument& document);
    static ConfigPortal* self(httpd_req_t* request);
    static esp_err_t handleIndex(httpd_req_t* request);
    CanMonitor monitor_{};
    uint8_t active_[parameterCount()]{};
    uint32_t monitor_time_ = 0;
    static esp_err_t handleMonitor(httpd_req_t* request);
    static esp_err_t handleStatus(httpd_req_t* request);
    static esp_err_t handleCatalog(httpd_req_t* request);
    static esp_err_t handleConfigGet(httpd_req_t* request);
    static esp_err_t handleConfigPost(httpd_req_t* request);
    static esp_err_t handleBackupList(httpd_req_t* request);
    static esp_err_t handleBackupSave(httpd_req_t* request);
    static esp_err_t handleBackupRestore(httpd_req_t* request);
    static esp_err_t handleLogList(httpd_req_t* request);
    static esp_err_t handleLogFile(httpd_req_t* request);
    static esp_err_t handleLogDelete(httpd_req_t* request);
    static esp_err_t handleProfileCopy(httpd_req_t* request);
    static esp_err_t handleSplashUpload(httpd_req_t* request);
    static esp_err_t handleSplashDelete(httpd_req_t* request);
    static esp_err_t handleLayoutImage(httpd_req_t* request);

    httpd_handle_t server_ = nullptr;
    Info info_{};
    SemaphoreHandle_t mutex_ = nullptr;
    SemaphoreHandle_t change_done_ = nullptr;
    // PSRAM, guarded by mutex_.
    AppConfig* snapshot_ = nullptr;
    AppConfig* pending_ = nullptr;
    LogSettings snapshot_logging_{};
    LogSettings pending_logging_{};
    CustomCanProfile* snapshot_custom_ = nullptr;
    CustomCanProfile* pending_custom_ = nullptr;
    bool snapshot_has_custom_ = false;
    bool pending_has_custom_ = false;
    bool change_ready_ = false;
    bool change_taken_ = false;
    bool change_saved_ = false;
};

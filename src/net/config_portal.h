#pragma once

#include <array>
#include <cstdint>

#include <esp_http_server.h>

// Wi-Fi access point and web page for configuration and log download.
// Started only in CONFIG mode (the dash is paused, RaceChrono BLE and
// logging are stopped) and fully shut down on exit to free internal RAM.
// Built only where DIY_DASH_WIFI is defined (5 inch board for now).
class ConfigPortal {
public:
    struct Info {
        std::array<char, 24> ssid{};
        std::array<char, 12> password{};
        std::array<char, 16> address{};
    };

    bool start();
    void stop();
    bool active() const { return server_ != nullptr; }
    unsigned clients() const;
    const Info& info() const { return info_; }

private:
    bool loadCredentials();
    static esp_err_t handleIndex(httpd_req_t* request);
    static esp_err_t handleStatus(httpd_req_t* request);
    static esp_err_t handleLogList(httpd_req_t* request);
    static esp_err_t handleLogFile(httpd_req_t* request);
    static esp_err_t handleLogDelete(httpd_req_t* request);

    httpd_handle_t server_ = nullptr;
    Info info_{};
};

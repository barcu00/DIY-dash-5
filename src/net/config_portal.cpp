#if defined(DIY_DASH_WIFI)
#include "net/config_portal.h"

#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <dirent.h>
#include <esp_heap_caps.h>
#include <esp_random.h>
#include <esp_vfs_fat.h>
#include <sys/stat.h>

#include <cctype>
#include <cstdio>
#include <cstring>

#include "logging/large_alloc.h"
#include "net/portal_page.h"
#include "settings/nvs_config_backend.h"

namespace {
constexpr const char* kLogDirectory = "/sdcard/logs";
constexpr std::size_t kChunk = 4096U;

// Only plain file names inside /logs: no paths, no "..".
bool safeName(const char* name) {
    if (name == nullptr || name[0] == '\0' || std::strlen(name) > 32U) return false;
    for (const char* c = name; *c; ++c)
        if (!std::isalnum(static_cast<unsigned char>(*c)) && *c != '.' && *c != '_' && *c != '-')
            return false;
    return std::strstr(name, "..") == nullptr;
}

const char* nameFromUri(const char* uri, const char* prefix) {
    const std::size_t length = std::strlen(prefix);
    return std::strncmp(uri, prefix, length) == 0 ? uri + length : nullptr;
}
}  // namespace

bool ConfigPortal::loadCredentials() {
    uint8_t mac[6] = {};
    WiFi.macAddress(mac);
    std::snprintf(info_.ssid.data(), info_.ssid.size(), "DIY-Dash-%02X%02X", mac[4], mac[5]);
    // A random 8-digit password, created once and kept in NVS.
    Preferences preferences;
    if (!ensureNvsPartition(NvsConfigBackend::kPartition) ||
        !preferences.begin("wifi", false, NvsConfigBackend::kPartition))
        return false;
    String stored = preferences.getString("password", "");
    if (stored.length() != 8U) {
        char generated[9];
        std::snprintf(generated, sizeof(generated), "%08lu",
                      static_cast<unsigned long>(esp_random() % 100000000UL));
        preferences.putString("password", generated);
        stored = generated;
    }
    preferences.end();
    std::snprintf(info_.password.data(), info_.password.size(), "%s", stored.c_str());
    return true;
}

bool ConfigPortal::start() {
    if (server_ != nullptr) return true;
    WiFi.mode(WIFI_AP);
    if (!loadCredentials() ||
        !WiFi.softAP(info_.ssid.data(), info_.password.data(), 6, 0, 2)) {
        WiFi.mode(WIFI_OFF);
        return false;
    }
    std::snprintf(info_.address.data(), info_.address.size(), "%s",
                  WiFi.softAPIP().toString().c_str());

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.max_open_sockets = 3;
    config.lru_purge_enable = true;
    config.stack_size = 6144;
    if (httpd_start(&server_, &config) != ESP_OK) {
        server_ = nullptr;
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        return false;
    }
    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, handleIndex, this},
        {"/api/status", HTTP_GET, handleStatus, this},
        {"/api/logs", HTTP_GET, handleLogList, this},
        {"/logs/*", HTTP_GET, handleLogFile, this},
        {"/api/logs/*", HTTP_DELETE, handleLogDelete, this},
    };
    for (const httpd_uri_t& route : routes) httpd_register_uri_handler(server_, &route);
    Serial.printf("[WIFI] CONFIG %s at http://%s\n", info_.ssid.data(), info_.address.data());
    return true;
}

void ConfigPortal::stop() {
    if (server_ != nullptr) httpd_stop(server_);
    server_ = nullptr;
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);  // stops and deinitializes Wi-Fi: its RAM is returned
}

unsigned ConfigPortal::clients() const {
    return server_ != nullptr ? WiFi.softAPgetStationNum() : 0U;
}

esp_err_t ConfigPortal::handleIndex(httpd_req_t* request) {
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, kPortalPage, HTTPD_RESP_USE_STRLEN);
}

esp_err_t ConfigPortal::handleStatus(httpd_req_t* request) {
    uint64_t total = 0U, free = 0U;
    const bool card = esp_vfs_fat_info("/sdcard", &total, &free) == ESP_OK;
    char json[192];
    std::snprintf(json, sizeof(json),
                  "{\"board\":\"%s\",\"card\":%s,\"total\":%llu,\"free\":%llu,"
                  "\"heap\":%u}",
#if defined(BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7)
                  "Waveshare 7 inch",
#else
                  "Waveshare 5 inch",
#endif
                  card ? "true" : "false", static_cast<unsigned long long>(total),
                  static_cast<unsigned long long>(free),
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)));
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, json, HTTPD_RESP_USE_STRLEN);
}

esp_err_t ConfigPortal::handleLogList(httpd_req_t* request) {
    httpd_resp_set_type(request, "application/json");
    httpd_resp_sendstr_chunk(request, "[");
    DIR* directory = opendir(kLogDirectory);
    bool first = true;
    if (directory != nullptr) {
        while (dirent* entry = readdir(directory)) {
            if (!safeName(entry->d_name)) continue;
            char path[64];
            std::snprintf(path, sizeof(path), "%s/%s", kLogDirectory, entry->d_name);
            struct stat info {};
            if (stat(path, &info) != 0 || !S_ISREG(info.st_mode)) continue;
            char item[96];
            std::snprintf(item, sizeof(item), "%s{\"name\":\"%s\",\"size\":%ld}",
                          first ? "" : ",", entry->d_name, static_cast<long>(info.st_size));
            httpd_resp_sendstr_chunk(request, item);
            first = false;
        }
        closedir(directory);
    }
    httpd_resp_sendstr_chunk(request, "]");
    return httpd_resp_sendstr_chunk(request, nullptr);
}

esp_err_t ConfigPortal::handleLogFile(httpd_req_t* request) {
    const char* name = nameFromUri(request->uri, "/logs/");
    if (!safeName(name)) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Bad name");
    char path[64];
    std::snprintf(path, sizeof(path), "%s/%s", kLogDirectory, name);
    FILE* file = std::fopen(path, "rb");
    if (file == nullptr) return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "No such log");
    char* buffer = static_cast<char*>(allocateLarge(kChunk));
    if (buffer == nullptr) {
        std::fclose(file);
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "No memory");
    }
    char disposition[80];
    std::snprintf(disposition, sizeof(disposition), "attachment; filename=\"%s\"", name);
    httpd_resp_set_type(request, "text/csv");
    httpd_resp_set_hdr(request, "Content-Disposition", disposition);
    esp_err_t result = ESP_OK;
    std::size_t read = 0U;
    while ((read = std::fread(buffer, 1U, kChunk, file)) > 0U) {
        result = httpd_resp_send_chunk(request, buffer, static_cast<ssize_t>(read));
        if (result != ESP_OK) break;
    }
    std::fclose(file);
    releaseLarge(buffer);
    if (result == ESP_OK) result = httpd_resp_send_chunk(request, nullptr, 0);
    return result;
}

esp_err_t ConfigPortal::handleLogDelete(httpd_req_t* request) {
    const char* name = nameFromUri(request->uri, "/api/logs/");
    if (!safeName(name)) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Bad name");
    char path[64];
    std::snprintf(path, sizeof(path), "%s/%s", kLogDirectory, name);
    if (std::remove(path) != 0)
        return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "No such log");
    return httpd_resp_sendstr(request, "{\"deleted\":true}");
}
#endif  // DIY_DASH_WIFI

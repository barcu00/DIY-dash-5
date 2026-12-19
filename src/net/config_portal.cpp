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
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ecu/can_profile_registry.h"
#include "logging/large_alloc.h"
#include "net/config_json.h"
#include "net/portal_images.h"
#include "net/portal_page.h"
#include "storage/splash_image.h"
#include "settings/nvs_config_backend.h"

namespace {
constexpr const char* kLogDirectory = "/sdcard/logs";
constexpr const char* kBackupDirectory = "/sdcard/backup";
constexpr std::size_t kChunk = 4096U;
constexpr std::size_t kMaxBody = 160U * 1024U;
constexpr const char* kBackupTemporaryPath = "/sdcard/backup/CFG.TMP";

class Lock {
public:
    explicit Lock(SemaphoreHandle_t mutex) : mutex_(mutex) { xSemaphoreTake(mutex_, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(mutex_); }
private:
    SemaphoreHandle_t mutex_;
};

// Only plain file names: no paths, no "..".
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

bool restoreSplashBackup() {
    if (access(SplashImage::kBackupPath, F_OK) != 0) return true;
    std::remove(SplashImage::kPath);
    return std::rename(SplashImage::kBackupPath, SplashImage::kPath) == 0;
}

// Replaces a file without deleting the previous good copy first. When a
// backup name is supplied, a failed final rename restores the old file.
bool replaceFile(const char* temporary, const char* target, const char* backup = nullptr) {
    const bool had_target = access(target, F_OK) == 0;
    if (backup != nullptr) {
        std::remove(backup);
        if (had_target && std::rename(target, backup) != 0) return false;
    } else if (had_target) {
        return false;  // numbered configuration backups must never overwrite
    }
    if (std::rename(temporary, target) != 0) {
        if (backup != nullptr && had_target) (void)restoreSplashBackup();
        return false;
    }
    if (backup != nullptr && had_target) std::remove(backup);
    return true;
}

esp_err_t sendJson(httpd_req_t* request, JsonDocument& document, const char* attachment = nullptr) {
    const std::size_t size = measureJson(document);
    char* text = static_cast<char*>(allocateLarge(size + 1U));
    if (text == nullptr) return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "No memory");
    serializeJson(document, text, size + 1U);
    httpd_resp_set_type(request, "application/json");
    char disposition[80];
    if (attachment != nullptr) {
        std::snprintf(disposition, sizeof(disposition), "attachment; filename=\"%s\"", attachment);
        httpd_resp_set_hdr(request, "Content-Disposition", disposition);
    }
    const esp_err_t result = httpd_resp_send(request, text, static_cast<ssize_t>(size));
    releaseLarge(text);
    return result;
}

esp_err_t sendError(httpd_req_t* request, const char* status, const char* message) {
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "application/json");
    char json[160];
    std::snprintf(json, sizeof(json), "{\"error\":\"%s\"}", message);
    return httpd_resp_sendstr(request, json);
}

esp_err_t sendFile(httpd_req_t* request, const char* path, const char* name, const char* type) {
    FILE* file = std::fopen(path, "rb");
    if (file == nullptr) return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "No such file");
    char* buffer = static_cast<char*>(allocateLarge(kChunk));
    if (buffer == nullptr) {
        std::fclose(file);
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "No memory");
    }
    char disposition[80];
    std::snprintf(disposition, sizeof(disposition), "attachment; filename=\"%s\"", name);
    httpd_resp_set_type(request, type);
    httpd_resp_set_hdr(request, "Content-Disposition", disposition);
    esp_err_t result = ESP_OK;
    std::size_t read = 0U;
    while ((read = std::fread(buffer, 1U, kChunk, file)) > 0U) {
        result = httpd_resp_send_chunk(request, buffer, static_cast<ssize_t>(read));
        if (result != ESP_OK) break;
    }
    std::fclose(file);
    releaseLarge(buffer);
    return result == ESP_OK ? httpd_resp_send_chunk(request, nullptr, 0) : result;
}

esp_err_t listDirectory(httpd_req_t* request, const char* directory_path) {
    httpd_resp_set_type(request, "application/json");
    httpd_resp_sendstr_chunk(request, "[");
    DIR* directory = opendir(directory_path);
    bool first = true;
    if (directory != nullptr) {
        while (dirent* entry = readdir(directory)) {
            if (!safeName(entry->d_name)) continue;
            char path[64];
            std::snprintf(path, sizeof(path), "%s/%s", directory_path, entry->d_name);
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

// Reads a request body into PSRAM. Caller releases the buffer.
char* readBody(httpd_req_t* request, std::size_t& length) {
    length = request->content_len;
    if (length == 0U || length > kMaxBody) return nullptr;
    char* body = static_cast<char*>(allocateLarge(length + 1U));
    if (body == nullptr) return nullptr;
    std::size_t received = 0U;
    while (received < length) {
        const int part = httpd_req_recv(request, body + received, length - received);
        if (part == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (part <= 0) {
            releaseLarge(body);
            return nullptr;
        }
        received += static_cast<std::size_t>(part);
    }
    body[length] = '\0';
    return body;
}
}  // namespace

ConfigPortal* ConfigPortal::self(httpd_req_t* request) {
    return static_cast<ConfigPortal*>(request->user_ctx);
}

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
    if (mutex_ == nullptr) mutex_ = xSemaphoreCreateMutex();
    if (change_done_ == nullptr) change_done_ = xSemaphoreCreateBinary();
    if (snapshot_ == nullptr) snapshot_ = createLarge<AppConfig>();
    if (pending_ == nullptr) pending_ = createLarge<AppConfig>();
    if (snapshot_custom_ == nullptr) snapshot_custom_ = createLarge<CustomCanProfile>();
    if (pending_custom_ == nullptr) pending_custom_ = createLarge<CustomCanProfile>();
    if (mutex_ == nullptr || change_done_ == nullptr || snapshot_ == nullptr || pending_ == nullptr ||
        snapshot_custom_ == nullptr || pending_custom_ == nullptr)
        return false;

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
    config.max_uri_handlers = 20;
    config.lru_purge_enable = true;
    config.stack_size = 8192;
    if (httpd_start(&server_, &config) != ESP_OK) {
        server_ = nullptr;
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_OFF);
        return false;
    }
    const httpd_uri_t routes[] = {
        {"/", HTTP_GET, handleIndex, this},
        {"/api/can", HTTP_GET, handleMonitor, this},
        {"/api/status", HTTP_GET, handleStatus, this},
        {"/api/catalog", HTTP_GET, handleCatalog, this},
        {"/api/config", HTTP_GET, handleConfigGet, this},
        {"/api/config", HTTP_POST, handleConfigPost, this},
        {"/api/backups", HTTP_GET, handleBackupList, this},
        {"/api/backup", HTTP_POST, handleBackupSave, this},
        {"/api/restore/*", HTTP_POST, handleBackupRestore, this},
        {"/backups/*", HTTP_GET, handleLogFile, this},
        {"/api/logs", HTTP_GET, handleLogList, this},
        {"/logs/*", HTTP_GET, handleLogFile, this},
        {"/api/logs/*", HTTP_DELETE, handleLogDelete, this},
        {"/api/profile/copy/*", HTTP_GET, handleProfileCopy, this},
        {"/api/splash", HTTP_POST, handleSplashUpload, this},
        {"/api/splash", HTTP_DELETE, handleSplashDelete, this},
        {"/img/layout/*", HTTP_GET, handleLayoutImage, this},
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

void ConfigPortal::setSnapshot(const AppConfig& config, const LogSettings& logging,
                               const CustomCanProfile* custom) {
    if (mutex_ == nullptr || snapshot_ == nullptr) return;
    Lock lock(mutex_);
    *snapshot_ = config;
    snapshot_logging_ = logging;
    snapshot_has_custom_ = custom != nullptr;
    if (custom != nullptr) *snapshot_custom_ = *custom;
}

const AppConfig* ConfigPortal::takeChange(LogSettings& logging, const CustomCanProfile*& custom) {
    custom = nullptr;
    if (mutex_ == nullptr) return nullptr;
    Lock lock(mutex_);
    if (!change_ready_ || change_taken_) return nullptr;
    change_taken_ = true;
    logging = pending_logging_;
    if (pending_has_custom_) custom = pending_custom_;
    return pending_;
}

// Configuration (and the CUSTOM profile when defined) as served and backed up.
void ConfigPortal::writeSnapshot(JsonDocument& document) {
    Lock lock(mutex_);
    writeConfigJson(*snapshot_, snapshot_logging_, document);
    if (snapshot_has_custom_)
        writeCustomProfileJson(*snapshot_custom_, document["customProfile"].to<JsonObject>());
}

// Applies a configuration document (POST /api/config or a backup).
esp_err_t ConfigPortal::applyDocument(httpd_req_t* request, JsonDocument& document) {
    AppConfig* candidate = createLarge<AppConfig>();
    CustomCanProfile* custom = createLarge<CustomCanProfile>();
    if (candidate == nullptr || custom == nullptr) {
        destroyLarge(candidate);
        destroyLarge(custom);
        return sendError(request, "500 Internal Server Error", "No memory");
    }
    LogSettings logging{};
    bool has_custom = false;
    {
        Lock lock(mutex_);
        *candidate = *snapshot_;
        logging = snapshot_logging_;
        has_custom = snapshot_has_custom_;
        *custom = *snapshot_custom_;
    }
    char error[96] = "Invalid settings";
    bool valid = readConfigJson(document.as<JsonVariantConst>(), *candidate, logging, error, sizeof(error));
    const bool sends_custom = document["customProfile"].is<JsonObjectConst>();
    if (valid && sends_custom)
        valid = readCustomProfileJson(document["customProfile"], *custom, error, sizeof(error));
    if (valid && std::strcmp(candidate->can.profile_id.data(), CustomCanProfile::kId) == 0 &&
        !has_custom && !sends_custom) {
        std::snprintf(error, sizeof(error), "Define the CUSTOM profile first");
        valid = false;
    }
    if (valid && !std::strcmp(candidate->can.profile_id.data(), "custom")) {
        auto* runtime = createLarge<CustomProfileRuntime>();
        const char* why = runtime && runtime->build(*custom)
            ? busError(*candidate, &runtime->profile()) : "Invalid CUSTOM profile";
        if (why) { std::snprintf(error,sizeof(error),"%s",why); valid=false; }
        destroyLarge(runtime);
    }
    valid = valid && candidate->validate().valid;
    const bool saved = valid && submit(*candidate, logging, sends_custom ? custom : nullptr);
    destroyLarge(candidate);
    destroyLarge(custom);
    if (!valid) return sendError(request, "400 Bad Request", error);
    if (!saved) return sendError(request, "500 Internal Server Error", "The dash could not save the settings");
    return httpd_resp_sendstr(request, "{\"saved\":true}");
}

esp_err_t ConfigPortal::handleProfileCopy(httpd_req_t* request) {
    const char* id = nameFromUri(request->uri, "/api/profile/copy/");
    const CanProfile* source = id != nullptr ? CanProfileRegistry::find(id) : nullptr;
    if (source == nullptr) return sendError(request, "404 Not Found", "Unknown profile");
    CustomCanProfile* copy = createLarge<CustomCanProfile>();
    if (copy == nullptr) return sendError(request, "500 Internal Server Error", "No memory");
    const std::size_t skipped = copyProfileToCustom(*source, *copy);
    JsonDocument document(LargeAllocator::instance());
    writeCustomProfileJson(*copy, document.to<JsonObject>());
    document["skipped"] = skipped;
    destroyLarge(copy);
    return sendJson(request, document);
}

void ConfigPortal::completeChange(bool saved) {
    {
        Lock lock(mutex_);
        change_saved_ = saved;
        change_ready_ = false;
        change_taken_ = false;
    }
    xSemaphoreGive(change_done_);
}

// Hands the candidate to the main loop and waits for the save result.
bool ConfigPortal::submit(const AppConfig& candidate, const LogSettings& logging,
                          const CustomCanProfile* custom) {
    {
        Lock lock(mutex_);
        if (change_ready_) return false;
        *pending_ = candidate;
        pending_logging_ = logging;
        pending_has_custom_ = custom != nullptr;
        if (custom != nullptr) *pending_custom_ = *custom;
        change_ready_ = true;
        change_taken_ = false;
        xSemaphoreTake(change_done_, 0);
    }
    if (xSemaphoreTake(change_done_, pdMS_TO_TICKS(8000)) != pdTRUE) {
        Lock lock(mutex_);
        if (!change_taken_) change_ready_ = false;
        return false;
    }
    Lock lock(mutex_);
    return change_saved_;
}

esp_err_t ConfigPortal::handleIndex(httpd_req_t* request) {
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    return httpd_resp_send(request, kPortalPage, HTTPD_RESP_USE_STRLEN);
}

void ConfigPortal::setMonitor(const CanMonitor& m, const CanPair& pair, uint32_t now) {
    Lock lock(mutex_);
    monitor_ = m;
    monitor_time_ = now;
    for (size_t i=0; i<parameterCount(); ++i)
        active_[i] = (pair.chassis.get(ParameterId(i)).valid ? 1 : 0) |
                     (pair.ecu.get(ParameterId(i)).valid ? 2 : 0);
}

esp_err_t ConfigPortal::handleMonitor(httpd_req_t* request) {
    auto* p = self(request);
    JsonDocument doc(LargeAllocator::instance());
    {
        Lock lock(p->mutex_);
        const auto& m = p->monitor_;
        doc["total"] = m.total;
        doc["overflow"] = m.overflow;
        auto rows = doc["rows"].to<JsonArray>();
        for (unsigned i=0; i<m.used; ++i) {
            const auto& r=m.rows[i];
            auto row=rows.add<JsonArray>();
            row.add(r.id); row.add(r.ext); row.add(r.dlc); row.add(r.count);
            row.add(r.hz(p->monitor_time_)); row.add(r.match);
            row.add(p->monitor_time_-r.last);
        }
        auto active=doc["active"].to<JsonArray>();
        for (auto mask : p->active_) active.add(mask);
    }
    return sendJson(request,doc);
}

esp_err_t ConfigPortal::handleStatus(httpd_req_t* request) {
    uint64_t total = 0U, free = 0U;
    const bool card = esp_vfs_fat_info("/sdcard", &total, &free) == ESP_OK;
    char json[192];
    std::snprintf(json, sizeof(json),
                  "{\"board\":\"%s\",\"card\":%s,\"total\":%llu,\"free\":%llu,\"heap\":%u,"
                  "\"splash\":%s}",
#if defined(BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7)
                  "Waveshare 7 inch",
#else
                  "Waveshare 5 inch",
#endif
                  card ? "true" : "false", static_cast<unsigned long long>(total),
                  static_cast<unsigned long long>(free),
                  static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL)),
                  card && access(SplashImage::kPath, F_OK) == 0 ? "true" : "false");
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, json, HTTPD_RESP_USE_STRLEN);
}

// Start screen image, already converted by the page: streamed to the card
// through a temporary file, so a broken upload never replaces a good one.
esp_err_t ConfigPortal::handleSplashUpload(httpd_req_t* request) {
    if (request->content_len != SplashImage::kFileBytes)
        return sendError(request, "400 Bad Request", "The image must be converted by this page");
    uint64_t total = 0U, free = 0U;
    if (esp_vfs_fat_info("/sdcard", &total, &free) != ESP_OK)
        return sendError(request, "409 Conflict", "Insert a TF card first");
    char* buffer = static_cast<char*>(allocateLarge(kChunk));
    FILE* file = buffer != nullptr ? std::fopen(SplashImage::kTemporaryPath, "wb") : nullptr;
    if (file == nullptr) {
        releaseLarge(buffer);
        return sendError(request, "500 Internal Server Error", "Cannot write the card");
    }
    std::size_t received = 0U;
    std::size_t header_received = 0U;
    uint8_t header[SplashImage::kHeaderBytes]{};
    bool ok = true;
    while (ok && received < SplashImage::kFileBytes) {
        const std::size_t want = std::min(kChunk, SplashImage::kFileBytes - received);
        const int part = httpd_req_recv(request, buffer, want);
        if (part == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (part <= 0) {
            ok = false;
            break;
        }
        if (header_received < SplashImage::kHeaderBytes) {
            const std::size_t copy = std::min<std::size_t>(
                static_cast<std::size_t>(part), SplashImage::kHeaderBytes - header_received);
            std::memcpy(header + header_received, buffer, copy);
            header_received += copy;
            if (header_received == SplashImage::kHeaderBytes && !SplashImage::validHeader(header))
                ok = false;
        }
        ok = ok && std::fwrite(buffer, 1U, static_cast<std::size_t>(part), file) ==
                       static_cast<std::size_t>(part);
        received += static_cast<std::size_t>(part);
    }
    ok = std::fclose(file) == 0 && ok &&
         header_received == SplashImage::kHeaderBytes &&
         received == SplashImage::kFileBytes;
    releaseLarge(buffer);
    if (!ok) {
        std::remove(SplashImage::kTemporaryPath);
        return sendError(request, "400 Bad Request", "Upload failed");
    }
    if (!replaceFile(SplashImage::kTemporaryPath, SplashImage::kPath,
                     SplashImage::kBackupPath))
        return sendError(request, "500 Internal Server Error", "Cannot write the card");
    return httpd_resp_sendstr(request, "{\"saved\":true}");
}

// Real screenshot of a layout (JPEG in flash) for the visual editor.
esp_err_t ConfigPortal::handleLayoutImage(httpd_req_t* request) {
    const char* index_text = nameFromUri(request->uri, "/img/layout/");
    const unsigned index = index_text != nullptr ? static_cast<unsigned>(std::atoi(index_text)) : 99U;
    constexpr unsigned kCount = sizeof(kLayoutImages) / sizeof(kLayoutImages[0]);
    if (index_text == nullptr || !std::isdigit(static_cast<unsigned char>(index_text[0])) || index >= kCount)
        return httpd_resp_send_err(request, HTTPD_404_NOT_FOUND, "No such layout");
    httpd_resp_set_type(request, "image/jpeg");
    httpd_resp_set_hdr(request, "Cache-Control", "max-age=86400");
    return httpd_resp_send(request, reinterpret_cast<const char*>(kLayoutImages[index].data),
                           static_cast<ssize_t>(kLayoutImages[index].size));
}

esp_err_t ConfigPortal::handleSplashDelete(httpd_req_t* request) {
    if (std::remove(SplashImage::kPath) != 0 && errno != ENOENT)
        return sendError(request, "500 Internal Server Error", "Cannot remove the image");
    std::remove(SplashImage::kBackupPath);
    return httpd_resp_sendstr(request, "{\"deleted\":true}");
}

esp_err_t ConfigPortal::handleCatalog(httpd_req_t* request) {
    ConfigPortal* portal = self(request);
    JsonDocument document(LargeAllocator::instance());
    {
        Lock lock(portal->mutex_);
        writeCatalogJson(*portal->snapshot_, document);
    }
    return sendJson(request, document);
}

esp_err_t ConfigPortal::handleConfigGet(httpd_req_t* request) {
    ConfigPortal* portal = self(request);
    JsonDocument document(LargeAllocator::instance());
    portal->writeSnapshot(document);
    char query[32] = {};
    const bool download = httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK &&
                          std::strstr(query, "download") != nullptr;
    return sendJson(request, document, download ? "diy-dash-config.json" : nullptr);
}

esp_err_t ConfigPortal::handleConfigPost(httpd_req_t* request) {
    ConfigPortal* portal = self(request);
    std::size_t length = 0U;
    char* body = readBody(request, length);
    if (body == nullptr) return sendError(request, "400 Bad Request", "Missing or too large body");
    JsonDocument document(LargeAllocator::instance());
    const DeserializationError parsed = deserializeJson(document, body, length);
    releaseLarge(body);
    if (parsed) return sendError(request, "400 Bad Request", "Invalid JSON");
    return portal->applyDocument(request, document);
}

esp_err_t ConfigPortal::handleBackupList(httpd_req_t* request) {
    return listDirectory(request, kBackupDirectory);
}

esp_err_t ConfigPortal::handleBackupSave(httpd_req_t* request) {
    ConfigPortal* portal = self(request);
    uint64_t total = 0U, free = 0U;
    if (esp_vfs_fat_info("/sdcard", &total, &free) != ESP_OK)
        return sendError(request, "409 Conflict", "No TF card");
    mkdir(kBackupDirectory, 0775);
    unsigned highest = 0U;
    if (DIR* directory = opendir(kBackupDirectory)) {
        while (dirent* entry = readdir(directory)) {
            unsigned index = 0U;
            if (std::sscanf(entry->d_name, "CFG%5u.JSN", &index) == 1 && index > highest) highest = index;
        }
        closedir(directory);
    }
    char name[16];
    std::snprintf(name, sizeof(name), "CFG%05u.JSN", highest + 1U);
    char path[64];
    std::snprintf(path, sizeof(path), "%s/%s", kBackupDirectory, name);
    JsonDocument document(LargeAllocator::instance());
    portal->writeSnapshot(document);
    std::remove(kBackupTemporaryPath);
    FILE* file = std::fopen(kBackupTemporaryPath, "w");
    if (file == nullptr) return sendError(request, "500 Internal Server Error", "Cannot write the card");
    const std::size_t size = measureJson(document);
    char* text = static_cast<char*>(allocateLarge(size + 1U));
    bool ok = text != nullptr;
    if (ok) {
        serializeJson(document, text, size + 1U);
        ok = std::fwrite(text, 1U, size, file) == size;
    }
    releaseLarge(text);
    ok = std::fclose(file) == 0 && ok;
    if (!ok || !replaceFile(kBackupTemporaryPath, path)) {
        std::remove(kBackupTemporaryPath);
        return sendError(request, "500 Internal Server Error", "Cannot write the card");
    }
    char json[64];
    std::snprintf(json, sizeof(json), "{\"saved\":\"%s\"}", name);
    return httpd_resp_sendstr(request, json);
}

esp_err_t ConfigPortal::handleBackupRestore(httpd_req_t* request) {
    ConfigPortal* portal = self(request);
    const char* name = nameFromUri(request->uri, "/api/restore/");
    if (!safeName(name)) return sendError(request, "400 Bad Request", "Bad name");
    char path[64];
    std::snprintf(path, sizeof(path), "%s/%s", kBackupDirectory, name);
    FILE* file = std::fopen(path, "rb");
    if (file == nullptr) return sendError(request, "404 Not Found", "No such backup");
    std::fseek(file, 0, SEEK_END);
    const long size = std::ftell(file);
    std::fseek(file, 0, SEEK_SET);
    char* text = size > 0 && static_cast<std::size_t>(size) <= kMaxBody
                     ? static_cast<char*>(allocateLarge(static_cast<std::size_t>(size)))
                     : nullptr;
    const bool read = text != nullptr &&
                      std::fread(text, 1U, static_cast<std::size_t>(size), file) ==
                          static_cast<std::size_t>(size);
    std::fclose(file);
    if (!read) {
        releaseLarge(text);
        return sendError(request, "500 Internal Server Error", "Cannot read the backup");
    }
    JsonDocument document(LargeAllocator::instance());
    const DeserializationError parsed = deserializeJson(document, text, static_cast<std::size_t>(size));
    releaseLarge(text);
    if (parsed) return sendError(request, "400 Bad Request", "The backup is not valid JSON");
    return portal->applyDocument(request, document);
}

esp_err_t ConfigPortal::handleLogList(httpd_req_t* request) {
    return listDirectory(request, kLogDirectory);
}

// Serves /logs/NAME (CSV) and /backups/NAME (JSON).
esp_err_t ConfigPortal::handleLogFile(httpd_req_t* request) {
    const bool backup = nameFromUri(request->uri, "/backups/") != nullptr;
    const char* name = nameFromUri(request->uri, backup ? "/backups/" : "/logs/");
    if (!safeName(name)) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, "Bad name");
    char path[64];
    std::snprintf(path, sizeof(path), "%s/%s", backup ? kBackupDirectory : kLogDirectory, name);
    return sendFile(request, path, name, backup ? "application/json" : "text/csv");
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

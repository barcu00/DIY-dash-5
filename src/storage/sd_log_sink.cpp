#include "storage/sd_log_sink.h"

#include <Arduino.h>
#include <dirent.h>
#include <driver/sdspi_host.h>
#include <driver/spi_common.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <cstring>

#include "logging/large_alloc.h"

namespace {
constexpr int kMosi = 11;
constexpr int kSck = 12;
constexpr int kMiso = 13;
constexpr uint32_t kMountRetryMs = 3000U;
constexpr uint32_t kSyncMs = 2000U;
constexpr uint32_t kFreeSpaceMs = 10000U;
constexpr std::size_t kChunk = 4096U;

class Lock {
public:
    explicit Lock(SemaphoreHandle_t mutex) : mutex_(mutex) { xSemaphoreTake(mutex_, portMAX_DELAY); }
    ~Lock() { xSemaphoreGive(mutex_); }
private:
    SemaphoreHandle_t mutex_;
};
}  // namespace

bool SdLogSink::begin() {
    ring_ = static_cast<char*>(allocateLarge(kRingBytes));
    mutex_ = xSemaphoreCreateMutex();
    close_done_ = xSemaphoreCreateBinary();
    if (ring_ == nullptr || mutex_ == nullptr || close_done_ == nullptr) return false;
    // Core 0: the UI and LVGL run on core 1.
    return xTaskCreatePinnedToCore(taskEntry, "sdlog", 4096, this, 2, &task_, 0) == pdPASS;
}

bool SdLogSink::mount() {
    if (!bus_ready_) {
        spi_bus_config_t bus{};
        bus.mosi_io_num = kMosi;
        bus.miso_io_num = kMiso;
        bus.sclk_io_num = kSck;
        bus.quadwp_io_num = -1;
        bus.quadhd_io_num = -1;
        bus.max_transfer_sz = 4096;
        const esp_err_t result = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
        if (result != ESP_OK && result != ESP_ERR_INVALID_STATE) return false;
        bus_ready_ = true;
    }
    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SPI2_HOST;
    host.max_freq_khz = 20000;
    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SPI2_HOST;
    slot.gpio_cs = SDSPI_SLOT_NO_CS;
    esp_vfs_fat_mount_config_t config{};
    config.format_if_mount_failed = false;
    config.max_files = 2;
    config.allocation_unit_size = 16U * 1024U;
    if (esp_vfs_fat_sdspi_mount(kMountPoint, &host, &slot, &config, &card_) != ESP_OK) {
        card_ = nullptr;
        return false;
    }
    mkdir(kLogDirectory, 0775);
    scanNextIndex();
    updateFreeSpace();
    Serial.printf("[SD] mounted, %u MB free, next log LOG%05u.CSV\n",
                  static_cast<unsigned>(free_kb_.load() / 1024U),
                  static_cast<unsigned>(next_index_));
    return true;
}

void SdLogSink::unmount() {
    if (card_ != nullptr) esp_vfs_fat_sdcard_unmount(kMountPoint, card_);
    card_ = nullptr;
    mounted_ = false;
    free_kb_ = 0U;
}

void SdLogSink::scanNextIndex() {
    uint32_t highest = 0U;
    DIR* directory = opendir(kLogDirectory);
    if (directory != nullptr) {
        while (dirent* entry = readdir(directory)) {
            unsigned index = 0U;
            if (std::sscanf(entry->d_name, "LOG%5u.CSV", &index) == 1 && index > highest)
                highest = index;
        }
        closedir(directory);
    }
    next_index_ = highest + 1U;
}

void SdLogSink::updateFreeSpace() {
    uint64_t total = 0U, free = 0U;
    if (esp_vfs_fat_info(kMountPoint, &total, &free) == ESP_OK)
        free_kb_ = static_cast<uint32_t>(free / 1024U);
}

bool SdLogSink::open(char* name, std::size_t capacity) {
    if (!mounted_) return false;
    Lock lock(mutex_);
    if (file_ != nullptr || next_index_ > 99999U) return false;
    char path[48];
    std::snprintf(path, sizeof(path), "%s/LOG%05u.CSV", kLogDirectory,
                  static_cast<unsigned>(next_index_));
    file_ = std::fopen(path, "w");
    if (file_ == nullptr) return false;
    std::snprintf(name, capacity, "LOG%05u.CSV", static_cast<unsigned>(next_index_));
    ++next_index_;
    head_ = 0U;
    count_ = 0U;
    write_error_ = false;
    close_requested_ = false;
    xSemaphoreTake(close_done_, 0);  // clear a stale signal
    return true;
}

bool SdLogSink::write(const char* data, std::size_t length) {
    Lock lock(mutex_);
    if (file_ == nullptr || write_error_ || length > kRingBytes - count_) return false;
    std::size_t tail = (head_ + count_) % kRingBytes;
    const std::size_t first = std::min(length, kRingBytes - tail);
    std::memcpy(ring_ + tail, data, first);
    std::memcpy(ring_, data + first, length - first);
    count_ += length;
    return true;
}

bool SdLogSink::close() {
    {
        Lock lock(mutex_);
        if (file_ == nullptr) return false;
        close_requested_ = true;
    }
    if (xSemaphoreTake(close_done_, pdMS_TO_TICKS(5000)) != pdTRUE) return false;
    Lock lock(mutex_);
    return close_ok_;
}

bool SdLogSink::drainOnce() {
    const char* chunk = nullptr;
    std::size_t length = 0U;
    FILE* file = nullptr;
    {
        Lock lock(mutex_);
        if (file_ == nullptr || count_ == 0U || write_error_) return false;
        file = file_;
        chunk = ring_ + head_;
        length = std::min({count_, kRingBytes - head_, kChunk});
    }
    const bool ok = std::fwrite(chunk, 1U, length, file) == length;
    Lock lock(mutex_);
    if (!ok) {
        write_error_ = true;
        return false;
    }
    head_ = (head_ + length) % kRingBytes;
    count_ -= length;
    return true;
}

void SdLogSink::finishClose() {
    FILE* file = nullptr;
    bool error = false;
    {
        Lock lock(mutex_);
        file = file_;
        error = write_error_;
    }
    if (file != nullptr) {
        error = std::fflush(file) != 0 || error;
        fsync(fileno(file));
        error = std::fclose(file) != 0 || error;
    }
    {
        Lock lock(mutex_);
        file_ = nullptr;
        close_requested_ = false;
        close_ok_ = !error;
        count_ = 0U;
        head_ = 0U;
    }
    updateFreeSpace();
    xSemaphoreGive(close_done_);
}

void SdLogSink::taskEntry(void* context) { static_cast<SdLogSink*>(context)->run(); }

void SdLogSink::run() {
    uint32_t last_sync = millis();
    uint32_t last_free = millis();
    for (;;) {
        if (!mounted_) {
            if (mount()) mounted_ = true;
            else {
                vTaskDelay(pdMS_TO_TICKS(kMountRetryMs));
                continue;
            }
        }
        while (drainOnce()) {}
        bool close_now = false;
        bool error = false;
        bool open = false;
        {
            Lock lock(mutex_);
            close_now = close_requested_ && (count_ == 0U || write_error_);
            error = write_error_;
            open = file_ != nullptr;
        }
        if (close_now) finishClose();
        const uint32_t now = millis();
        if (open && !close_now && now - last_sync >= kSyncMs) {
            last_sync = now;
            FILE* file = nullptr;
            {
                Lock lock(mutex_);
                file = file_;
            }
            if (file != nullptr) {
                std::fflush(file);
                fsync(fileno(file));
            }
        }
        if (!open && now - last_free >= kFreeSpaceMs) {
            last_free = now;
            updateFreeSpace();
        }
        // A failed write usually means the card was removed: close the file
        // when asked and remount once it is back.
        if (error && !open) unmount();
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

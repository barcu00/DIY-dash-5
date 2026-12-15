#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/task.h>
#include <sd_protocol_types.h>

#include "logging/data_logger.h"

// Log files on the TF card (SPI: MOSI 11, SCK 12, MISO 13, CS = EXIO4 held
// low by BoardDisplay::enableSdCard()). A background task mounts the card,
// retries when it is missing and writes buffered rows, so the UI loop
// never waits for the card except when a log is closed.
class SdLogSink : public LogSink {
public:
    static constexpr const char* kMountPoint = "/sdcard";
    static constexpr const char* kLogDirectory = "/sdcard/logs";
    static constexpr std::size_t kRingBytes = 64U * 1024U;

    bool begin();
    bool available() override { return mounted_.load(); }
    bool open(char* name, std::size_t capacity) override;
    bool write(const char* data, std::size_t length) override;
    bool close() override;
    uint64_t freeBytes() override { return static_cast<uint64_t>(free_kb_.load()) * 1024U; }

private:
    static void taskEntry(void* context);
    void run();
    bool mount();
    void unmount();
    void scanNextIndex();
    void updateFreeSpace();
    bool drainOnce();
    void finishClose();

    std::atomic<bool> mounted_{false};
    std::atomic<uint32_t> free_kb_{0U};
    SemaphoreHandle_t mutex_ = nullptr;
    SemaphoreHandle_t close_done_ = nullptr;
    TaskHandle_t task_ = nullptr;
    sdmmc_card_t* card_ = nullptr;
    bool bus_ready_ = false;
    // Guarded by mutex_.
    char* ring_ = nullptr;
    std::size_t head_ = 0U;
    std::size_t count_ = 0U;
    FILE* file_ = nullptr;
    bool close_requested_ = false;
    bool close_ok_ = false;
    bool write_error_ = false;
    uint32_t next_index_ = 1U;
};

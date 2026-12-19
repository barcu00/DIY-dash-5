#include <Arduino.h>
#include "app/app.h"
#include "logging/large_alloc.h"

// The whole application state (UI, configuration copies, telemetry) lives
// in PSRAM: internal RAM is kept for Wi-Fi, BLE, DMA and stacks.
App* app = nullptr;

// NVS migration still stages legacy structs on this stack at boot. Runtime
// saves and settings edits keep their AppConfig working copies on the heap.
SET_LOOP_TASK_STACK_SIZE(32768);

void setup() {
    Serial.begin(115200);
    delay(250);
    Serial.println();
#if defined(BOARD_WAVESHARE_ESP32_S3_TOUCH_LCD_7)
    Serial.println("DIY Dash - ESP32-S3 Touch-LCD-7");
#else
    Serial.println("DIY Dash - ESP32-S3 Touch-LCD-5");
#endif
    app = createLarge<App>();
    if (app == nullptr) {
        Serial.println("[DIY Dash] FATAL: cannot allocate the application");
        return;
    }
    app->begin();
}

void loop() {
    if (app == nullptr) {
        delay(1000);
        return;
    }
    app->loop();
}

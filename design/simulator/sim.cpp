// Browser simulator of the 5" dashboard (800 x 480).
//
// Runs the production Ui, LVGL 8.4 and telemetry code compiled to
// WebAssembly. Only the hardware is replaced: the panel is an HTML canvas,
// touch is the mouse or a finger, settings are kept in memory, data comes
// from the DEMO source. The loop follows App::loop.
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <emscripten.h>
#include <lvgl.h>

#include "alarms/tile_warning_engine.h"
#include "board/lvgl_memory.h"
#include "config/dashboard_config.h"
#include "ecu/ecu_can_decoder.h"
#include "logging/data_logger.h"
#include "odometer/distance_source.h"
#include "odometer/odometer_model.h"
#include "racechrono/racechrono_telemetry.h"
#include "settings/app_config.h"
#include "settings/config_repository.h"
#include "telemetry/composite_telemetry_view.h"
#include "telemetry/telemetry_manager.h"
#include "ui/frame_scheduler.h"
#include "ui/ui.h"

alignas(std::max_align_t) unsigned char pool[LV_MEM_SIZE];
uintptr_t diy_lvgl_memory = reinterpret_cast<uintptr_t>(pool);

namespace {
constexpr int kWidth = 800;
constexpr int kHeight = 480;

// Settings survive until the page is reloaded.
class MemoryBackend : public ConfigBackend {
public:
    std::size_t storedSize() const override { return stored_; }
    bool read(void* data, std::size_t size) override {
        if (stored_ == 0U || size != stored_) return false;
        std::memcpy(data, bytes_.data(), size);
        return true;
    }
    bool write(const void* data, std::size_t size) override {
        if (size > bytes_.size()) return false;
        std::memcpy(bytes_.data(), data, size);
        stored_ = size;
        return true;
    }
    bool erase() override { stored_ = 0U; return true; }
private:
    std::array<uint8_t, sizeof(AppConfig)> bytes_{};
    std::size_t stored_ = 0U;
};

// Virtual TF card: accepts log data and discards it, so the LOGGING page,
// auto start and the REC mark can be tried in the browser.
class SimLogSink : public LogSink {
public:
    bool available() override { return true; }
    bool open(char* name, std::size_t capacity) override {
        std::snprintf(name, capacity, "LOG%05u.CSV", ++index_);
        return true;
    }
    bool write(const char*, std::size_t length) override { written_ += length; return true; }
    bool close() override { return true; }
    uint64_t freeBytes() override { return 31000000000ULL - written_; }
private:
    unsigned index_ = 0U;
    uint64_t written_ = 0U;
};

lv_color_t draw_buffer[kWidth * kHeight];
uint8_t rgba[kWidth * kHeight * 4];
int pointer_x = 0, pointer_y = 0;
bool pointer_down = false;
// A quick click can press and release between two LVGL reads; keep the
// press until LVGL has seen it once so short taps are not lost.
bool press_pending = false;

MemoryBackend backend;
ConfigRepository repository(backend);
AppConfig config;
BoardDisplay board;
EcuCanDecoder decoder(nullptr, 0U);
TelemetryManager telemetry(decoder, DashboardConfig::kCanTimeoutMs);
RaceChronoTelemetry racechrono;
OdometerModel odometer;
TileWarningEngine warnings;
FrameScheduler scheduler;
Ui ui;
SimLogSink sim_card;
DataLogger logger(&sim_card);
uint32_t last_tick_ms = 0U;
uint32_t ui_updates = 0U;

EM_JS(void, blit_frame, (const uint8_t* pixels, int width, int height), {
    const canvas = document.getElementById('lcd');
    if (!canvas) return;
    const context = canvas.getContext('2d');
    const view = new Uint8ClampedArray(HEAPU8.buffer, pixels, width * height * 4);
    context.putImageData(new ImageData(new Uint8ClampedArray(view), width, height), 0, 0);
});

void flush(lv_disp_drv_t* driver, const lv_area_t* area, lv_color_t* pixels) {
    for (int y = area->y1; y <= area->y2; ++y) {
        for (int x = area->x1; x <= area->x2; ++x) {
            lv_color32_t c;
            c.full = lv_color_to32(*pixels++);
            uint8_t* out = &rgba[(y * kWidth + x) * 4];
            out[0] = c.ch.red; out[1] = c.ch.green; out[2] = c.ch.blue; out[3] = 255;
        }
    }
    if (lv_disp_flush_is_last(driver)) blit_frame(rgba, kWidth, kHeight);
    lv_disp_flush_ready(driver);
}

void readPointer(lv_indev_drv_t*, lv_indev_data_t* data) {
    data->point.x = static_cast<lv_coord_t>(pointer_x);
    data->point.y = static_cast<lv_coord_t>(pointer_y);
    data->state = pointer_down || press_pending ? LV_INDEV_STATE_PRESSED
                                                : LV_INDEV_STATE_RELEASED;
    press_pending = false;
}

uint32_t nowMs() { return static_cast<uint32_t>(emscripten_get_now()); }

RuntimeDiagnostics diagnostics(uint32_t now) {
    RuntimeDiagnostics d{};
    d.display_ok = d.touch_ok = true;
    d.uptime_ms = now;
    d.ui_updates = ui_updates;
    return d;
}

UiRuntimeStatus runtimeStatus() {
    UiRuntimeStatus status;
    status.can_status = telemetry.canStatus();
    status.demo_active = telemetry.demoActive();
    status.can_bitrate = config.can.bitrate;
    status.can_timeout_ms = config.can.timeout_ms;
    status.decoder_mappings = telemetry.mappingCount();
    return status;
}

void serviceConfigCommit() {
    const ConfigCommitRequest* commit = ui.takeConfigCommit();
    if (commit == nullptr) return;
    const uint32_t revision = commit->revision;
    const bool saved = commit->kind == ConfigCommitKind::FactoryReset
                           ? repository.reset(config)
                           : repository.saveCandidate(commit->candidate, config);
    ui.completeConfigCommit(revision, saved);
}

void frame() {
    const uint32_t now = nowMs();
    lv_tick_inc(now - last_tick_ms);
    last_tick_ms = now;
    serviceConfigCommit();
    (void)ui.takeRaceChronoRestart();
    (void)ui.takeWarningTest();
    telemetry.update(now);
    const CompositeTelemetryView view(telemetry.state(), racechrono, &odometer);
    // DEMO data never counts towards the odometer, exactly as on the board.
    odometer.integrate(selectDistanceSpeed(odometer.settings(), view,
                                           telemetry.demoActive()), now);
    logger.service(view, config.units, config.data_source, nullptr, config.racechrono.enabled, now);
    if (scheduler.takeShift(now)) {
        warnings.evaluate(config, view, now);
        ui.updateShiftLight(telemetry.state(), now, config.shift);
    }
    if (scheduler.takeRender(now)) {
        ++ui_updates;
        ui.update(view, diagnostics(now), runtimeStatus(), config, warnings);
    }
    lv_timer_handler();
}
}  // namespace

extern "C" EMSCRIPTEN_KEEPALIVE void sim_pointer(int x, int y, int down) {
    pointer_x = x < 0 ? 0 : x >= kWidth ? kWidth - 1 : x;
    pointer_y = y < 0 ? 0 : y >= kHeight ? kHeight - 1 : y;
    if (down != 0 && !pointer_down) press_pending = true;
    pointer_down = down != 0;
}

int main() {
    lv_init();
    static lv_disp_draw_buf_t buffer;
    lv_disp_draw_buf_init(&buffer, draw_buffer, nullptr, kWidth * kHeight);
    static lv_disp_drv_t display;
    lv_disp_drv_init(&display);
    display.hor_res = kWidth;
    display.ver_res = kHeight;
    display.draw_buf = &buffer;
    display.flush_cb = flush;
    lv_disp_drv_register(&display);
    static lv_indev_drv_t touch;
    lv_indev_drv_init(&touch);
    touch.type = LV_INDEV_TYPE_POINTER;
    touch.read_cb = readPointer;
    lv_indev_drv_register(&touch);

    repository.load(config);  // empty backend: factory defaults
    const uint32_t now = nowMs();
    last_tick_ms = now;
    telemetry.selectSource(DataSource::Demo, now);
    ui.setDataContext(DataSource::Demo, nullptr);
    ui.setOdometer(&odometer);
    ui.setLogger(&logger);
    ui.begin(config, board);
    telemetry.update(now);
    const CompositeTelemetryView view(telemetry.state(), racechrono, &odometer);
    warnings.evaluate(config, view, now);
    ui.update(view, diagnostics(now), runtimeStatus(), config, warnings);
    ui.updateShiftLight(telemetry.state(), now, config.shift);
    scheduler.reset(now);
    emscripten_set_main_loop(frame, 0, 1);
    return 0;
}

// Browser simulator of the 5" dashboard (800 x 480).
//
// Runs the production Ui, LVGL 8.4 and telemetry code compiled to
// WebAssembly. Only the hardware is replaced: the panel is an HTML canvas,
// touch is the mouse or a finger, settings use browser storage.
#include <array>
#include <algorithm>
#include <cmath>
#include <string>
#include "net/config_json.h"
#include "net/portal_page.h"
#include "ecu/can_pair.h"
#include "telemetry/mock_telemetry.h"
#include "ui/dashboard_layout.h"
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

// Stage dashboard commits before exporting to the browser.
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

class SimLogSink : public LogSink {
public:
    bool available() override { return true; }
    bool open(char* name, std::size_t capacity) override {
        written_=0;
        EM_ASM({ window.csv=""; });
        std::snprintf(name, capacity, "LOG%05u.CSV", ++index_);
        return true;
    }
    bool write(const char* data, std::size_t length) override {
        if(written_+length>8388608) return false;
        EM_ASM({ window.csv+=UTF8ToString($0,$1); },data,length);
        written_+=length;
        return true;
    }
    bool close() override { return true; }
    uint64_t freeBytes() override { return 8388608ULL - written_; }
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

CanPair pair;
CanMonitor monitor;
MockTelemetry drive;
CustomCanProfile custom;
CustomProfileRuntime runtime;
int rpm=-1, coolant=-1, oil=-1, displayed=-1;
uint32_t warningEnd=0, lastCan=0, lastRace=0;
bool paused=false;

void sources() {
    const auto now=nowMs();
    pair.configure(config);
    monitor={};
    telemetry.selectProfile(pair.profile(),now);
    telemetry.selectSource(config.data_source,now);
    telemetry.setCanTimeout(config.can.timeout_ms);
    telemetry.setCanInitialized(true,now);
    ui.setDataContext(config.data_source,pair.profile());
    racechrono={};
}

std::string json;
const char* encoded(JsonDocument& doc) {
    json.clear();
    serializeJson(doc,json);
    return json.c_str();
}

extern "C" EMSCRIPTEN_KEEPALIVE const char* sim_portal(){ return kPortalPage; }

extern "C" EMSCRIPTEN_KEEPALIVE const char* sim_copy(const char* id) {
    auto p=CanProfileRegistry::find(id);
    if (!p) return "null";
    CustomCanProfile copy;
    auto skipped=copyProfileToCustom(*p,copy);
    JsonDocument doc;
    writeCustomProfileJson(copy,doc.to<JsonObject>());
    doc["skipped"]=skipped;
    return encoded(doc);
}

extern "C" EMSCRIPTEN_KEEPALIVE const char* sim_json(int kind) {
    JsonDocument doc;
    if (kind==1) writeCatalogJson(config,doc);
    else if (kind==2) {
        doc["total"]=monitor.total;
        doc["overflow"]=monitor.overflow;
        auto rows=doc["rows"].to<JsonArray>();
        auto now=nowMs();
        for(unsigned i=0;i<monitor.used;i++){
            auto& r=monitor.rows[i];
            auto a=rows.add<JsonArray>();
            a.add(r.id); a.add(r.ext); a.add(r.dlc); a.add(r.count);
            a.add(r.hz(now)); a.add(r.match); a.add(now-r.last);
        }
        auto active=doc["active"].to<JsonArray>();
        for(unsigned i=0;i<parameterCount();i++)
            active.add(pair.chassis.get(ParameterId(i)).valid+2*pair.ecu.get(ParameterId(i)).valid);
    } else {
        writeConfigJson(config,logger.settings(),doc);
        if(custom.signal_count) writeCustomProfileJson(custom,doc["customProfile"].to<JsonObject>());
    }
    return encoded(doc);
}

void persist() {
    EM_ASM({ window.storeDash(UTF8ToString($0)); },sim_json(0));
}

const char* check(const AppConfig& next,const CustomCanProfile* profile){
    CustomProfileRuntime probe;
    if(profile && !probe.build(*profile)) return "Invalid custom profile";
    if(auto error=busError(next,profile?&probe.profile():nullptr)) return error;
    if(profile){
        custom=*profile;
        runtime.build(custom);
        CanProfileRegistry::setCustom(&runtime.profile());
    }
    return nullptr;
}

extern "C" EMSCRIPTEN_KEEPALIVE const char* sim_apply(const char* body){
    JsonDocument doc;
    static char error[160];
    if(deserializeJson(doc,body)) return "Invalid JSON";
    auto next=config;
    auto logs=logger.settings();
    if(!readConfigJson(doc.as<JsonVariantConst>(),next,logs,error,sizeof error)) return error;
    CustomCanProfile incoming;
    bool changed=!doc["customProfile"].isNull();
    if(changed && !readCustomProfileJson(doc["customProfile"],incoming,error,sizeof error)) return error;
    if(!next.validate().valid) return "Invalid shift light thresholds or CAN settings";
    if(auto reason=check(next,changed?&incoming:nullptr)) return reason;
    config=next;
    logger.setSettings(logs);
    sources();
    ui.configReplaced();
    persist();
    return "";
}

extern "C" EMSCRIPTEN_KEEPALIVE int sim_control(int op,int v){
    switch(op){
        case 0: rpm=v; break;
        case 1: coolant=v; break;
        case 2: oil=v; break;
        case 3: warningEnd=nowMs()+5000; break;
        case 4: if(logger.status().recording) logger.requestStop(); else logger.requestStart(); break;
        case 5: paused=v; break;
        case 6: return displayed;
        case 7: return monitor.total;
        case 8: return racechrono.snapshotStatus(nowMs()).active_channels;
        case 9: return logger.status().recording;
        case 10: return warnings.nextModal().has_value();
        case 11: return config.data_source==DataSource::Can;
        case 12: return config.racechrono.enabled;
    }
    return 0;
}

// Invert passive signal definitions to exercise the real decoder and RX mapping.
// Overlapping fields are illustrative, not recordings from a vehicle.
void inject(const CanFrameDefinition& def,const VehicleState& state,uint32_t now){
    CanFrame f{};
    f.id=def.can_id; f.extended=def.extended; f.dlc=def.expected_dlc;
    if(f.dlc>8) return;
    for(unsigned i=0;i<def.signal_count;i++){
        const auto& s=def.signals[i];
        const unsigned n=1u<<(unsigned(s.raw_type)/2);
        if(s.byte_offset+n>f.dlc || s.raw_shift>=32) continue;
        auto x=state.get(s.signal);
        double value=x.valid?x.value:0;
        uint32_t mask=s.raw_mask?s.raw_mask:0xffffffffu;
        uint32_t raw=0;
        if(s.kind==CanSignalKind::MaskedFlag){
            for(unsigned k=0;k<64;k++)
                if(bool((s.active_values_mask>>k)&1)==(value!=0)){raw=k;break;}
        } else if(s.scale){
            double limit=double(1ULL<<(8*n-(unsigned(s.raw_type)&1)));
            raw=uint32_t(int64_t(std::clamp(std::round((value-s.bias)/s.scale),
                (unsigned(s.raw_type)&1)?-limit:0.,limit-1)));
        }
        raw=(raw<<s.raw_shift)&mask;
        for(unsigned j=0;j<n;j++){
            auto& b=f.data[s.byte_offset+(s.byte_order==ByteOrder::Little?j:n-1-j)];
            b=(b & ~(mask>>(8*j))) | (raw>>(8*j));
        }
    }
    for(unsigned j=0;j<2 && def.discriminator_offset+j<f.dlc;j++){
        auto& b=f.data[def.discriminator_offset+j];
        b=(b & ~(def.discriminator_mask>>(8*j))) | (def.discriminator_value>>(8*j));
    }
    telemetry.accept(f,now);
    monitor.observe(f,telemetry.lastMatch(),now);
}

void simulateRace(uint32_t now){
    int t=now%93000, lap=4+now/93000, wave=int(400*std::sin(now*.001));
    const int32_t raw[]={lap,t,t*4/10,lap-1,93000,2,92250,2,92250,wave,120,
        t%31000,t%31000*4/10,int(now)+279000,int(now)*4/10+111600,int(now),
        14400+wave,1320,t*360/930,313000000+wave,126000000-wave,14,3,80,95,120,150,
        100,wave,wave*2,300,int(std::hypot(wave*2,300)),wave};
    for(unsigned i=0;i<33;i++){
        RaceChronoValueBatch batch{};
        batch.count=1;
        batch.values[0]={uint8_t(i+1),raw[i]};
        racechrono.markConfigured(ParameterId(unsigned(ParameterId::RcLapNumber)+i));
        racechrono.acceptBatch(batch,now);
    }
}

UiRuntimeStatus runtimeStatus() {
    UiRuntimeStatus status{};
    status.monitor=&monitor;
    status.received_frames=monitor.total;
    status.can_mode=pair.combined.uds && pair.enabled?"UDS unavailable":"simulated RX";
    status.racechrono_connection=config.racechrono.enabled?RaceChronoConnectionState::Active:RaceChronoConnectionState::Disabled;
    status.racechrono=racechrono.snapshotStatus(nowMs());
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
    if(saved){ sources(); persist(); }
    ui.completeConfigCommit(revision, saved);
}

void frame() {
    const uint32_t now = nowMs();
    lv_tick_inc(now - last_tick_ms);
    last_tick_ms = now;
    serviceConfigCommit();
    if(auto p=ui.takeCustomProfileSave()){
        bool ok=!check(config,p);
        if(ok){ sources(); persist(); }
        ui.completeCustomProfileSave(ok);
    }
    if(ui.takeConfigModeRequest()) EM_ASM({ window.openPortal(); });
    if(ui.takeRaceChronoRestart()) racechrono={};
    (void)ui.takeWarningTest();
    if(config.racechrono.enabled && now-lastRace>=100){
        simulateRace(now);
        lastRace=now;
    }
    auto overrideValues=[now](VehicleState& v){
        if(rpm>=0) v.set(ParameterId::Rpm,rpm,now);
        if(oil>=0) v.set(ParameterId::OilTemperature,oil,now);
        if(coolant>=0) v.set(ParameterId::Clt,coolant,now);
    };
    if(config.data_source==DataSource::Can && !paused && pair.enabled && now-lastCan>=30){
        lastCan=now;
        drive.update(now);
        VehicleState v=drive.state();
        overrideValues(v);
        for(unsigned i=0;i<pair.combined.frame_count;i++) inject(pair.frames[i],v,now);
    }
    telemetry.update(now);
    VehicleState engine=telemetry.state();
    if(telemetry.demoActive()) overrideValues(engine);
    if(now<warningEnd) engine.set(ParameterId::Clt,125,now);
    const auto& r=engine.get(ParameterId::Rpm);
    displayed=r.valid?int(r.value):-1;
    const CompositeTelemetryView view(engine,racechrono,&odometer,&pair.chassis,&pair.ecu);
    odometer.integrate(selectDistanceSpeed(odometer.settings(),view,telemetry.demoActive()),now);
    logger.service(view,config.units,config.data_source,pair.profile(),config.racechrono.enabled,now);
    if(logger.takeSettingsChanged()) persist();
    if (scheduler.takeShift(now)) {
        if(now<warningEnd){
            AppConfig test=config;
            auto& tile=activeTiles(test,PageId::Dash)[0];
            tile.parameter=ParameterId::Clt;
            tile.can_source=0;
            tile.visible=true;
            tile.warning={true,WarningDirection::Above,110.f,2.f,0U};
            warnings.evaluate(test,view,now);
        } else warnings.evaluate(config,view,now);
        ui.updateShiftLight(engine,now,config.shift);
    }
    if (scheduler.takeRender(now)) {
        ++ui_updates;
        ui.update(view, diagnostics(now), runtimeStatus(), config, warnings);
    }
    static int brightness=-1;
    if(brightness!=board.brightness_percent){
        brightness=board.brightness_percent;
        EM_ASM({ document.getElementById('lcd').style.filter='brightness('+($0 || 100)+'%)'; },brightness);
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
    telemetry.attach(&pair);
    sources();
    ui.setCustomProfile(&custom);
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

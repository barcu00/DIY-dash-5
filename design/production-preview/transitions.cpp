#include <array>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <lvgl.h>
#include "ui/ui.h"
#include "ui/dashboard_layout.h"
#include "ui/tile_engine.h"
#include "ecu/can_profile_registry.h"
#include "board/lvgl_memory.h"

alignas(std::max_align_t) unsigned char pool[LV_MEM_SIZE];
uintptr_t diy_lvgl_memory=reinterpret_cast<uintptr_t>(pool);
static lv_color_t buffers[2][800*480];
static lv_color_t captured[800*480];
static const char* capture_folder=nullptr;
static lv_obj_t* find(lv_obj_t* root,const lv_obj_class_t* type,const char* text=nullptr) {
    if(lv_obj_check_type(root,type) && (!text || !std::strcmp(lv_label_get_text(root),text)))return root;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(root);++i) {
        auto* result=find(lv_obj_get_child(root,i),type,text);if(result)return result;
    }
    return nullptr;
}
static lv_obj_t* findContaining(lv_obj_t* root,const char* text) {
    if(lv_obj_check_type(root,&lv_label_class) && std::strstr(lv_label_get_text(root),text))return root;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(root);++i) {
        auto* result=findContaining(lv_obj_get_child(root,i),text);if(result)return result;
    }
    return nullptr;
}
static unsigned countType(lv_obj_t* root,const lv_obj_class_t* type) {
    unsigned count=lv_obj_check_type(root,type) ? 1U:0U;
    for(uint32_t i=0;i<lv_obj_get_child_cnt(root);++i)count+=countType(lv_obj_get_child(root,i),type);
    return count;
}
static lv_obj_t* button(lv_obj_t* root,const char* text) {
    if(lv_obj_check_type(root,&lv_btn_class)) {
        auto* label=find(root,&lv_label_class,text);if(label)return root;
    }
    for(uint32_t i=0;i<lv_obj_get_child_cnt(root);++i) {
        auto* found=button(lv_obj_get_child(root,i),text);if(found)return found;
    }
    return nullptr;
}
// Ui::createDataPage adds the shift light, the RPM scale and the status
// band before one object per tile slot.
static lv_obj_t* tileObject(lv_obj_t* page,uint32_t slot) {
    return lv_obj_get_child(page,3U+slot);
}
static void click(const char* text) {
    auto* target=button(lv_scr_act(),text);assert(target);
    lv_event_send(target,LV_EVENT_CLICKED,nullptr);
}
static void clickOn(lv_obj_t* root,const char* text) {
    auto* target=button(root,text);assert(target);
    lv_event_send(target,LV_EVENT_CLICKED,nullptr);
}
static void choosePickerRow(const char* category,const char* name) {
    click(category);
    for(unsigned page=0;page<32;page++) {
        auto* row_text=findContaining(lv_scr_act(),name);
        if(row_text) {
            auto* row=lv_obj_get_parent(row_text);
            assert(lv_obj_check_type(row,&lv_btn_class));
            lv_event_send(row,LV_EVENT_CLICKED,nullptr);
            return;
        }
        auto* next=button(lv_scr_act(),">");assert(next);
        assert(!lv_obj_has_state(next,LV_STATE_DISABLED));
        lv_event_send(next,LV_EVENT_CLICKED,nullptr);
    }
    assert(false && "Parameter picker row was not found");
}
static void flush(lv_disp_drv_t* driver,const lv_area_t* area,lv_color_t* pixels) {
    if(driver->direct_mode)std::memcpy(captured,pixels,sizeof(captured));
    else for(int y=area->y1;y<=area->y2;y++)for(int x=area->x1;x<=area->x2;x++)captured[y*800+x]=*pixels++;
    lv_disp_flush_ready(driver);
}
static void screenshot(const char* name,const char* prefix="editor-") {
    if(!capture_folder)return;
    lv_obj_invalidate(lv_scr_act());lv_refr_now(nullptr);
    char path[512];std::snprintf(path,sizeof(path),"%s/%s%s.ppm",capture_folder,prefix,name);
    auto* f=std::fopen(path,"wb");assert(f);std::fprintf(f,"P6\n800 480\n255\n");
    for(auto pixel:captured) {lv_color32_t p;p.full=lv_color_to32(pixel);const unsigned char rgb[]={p.ch.red,p.ch.green,p.ch.blue};std::fwrite(rgb,1,3,f);}
    std::fclose(f);
}
// Ui hands out a pointer to its pending commit; tests keep a copy.
static bool takeCommit(Ui& ui,ConfigCommitRequest& request) {
    const ConfigCommitRequest* pending=ui.takeConfigCommit();
    if(!pending)return false;
    request=*pending;return true;
}
int main(int argc,char** argv) {
    if(argc>2)capture_folder=argv[2];
    lv_init();lv_disp_draw_buf_t buffer;lv_disp_draw_buf_init(&buffer,buffers[0],buffers[1],800*480);
    lv_disp_drv_t driver;lv_disp_drv_init(&driver);driver.hor_res=800;driver.ver_res=480;
    driver.draw_buf=&buffer;driver.direct_mode=argc>3 && !std::strcmp(argv[3],"--partial") ? 0:1;driver.flush_cb=flush;lv_disp_drv_register(&driver);
    AppConfig config=AppConfig::defaults();BoardDisplay board;Ui ui;
    const bool center=argc>1 && !std::strcmp(argv[1],"--center");
    const bool track=argc>1 && !std::strcmp(argv[1],"--track");
    const bool psi=argc>1 && !std::strcmp(argv[1],"--psi");
    const bool tempunits=argc>1 && !std::strcmp(argv[1],"--tempunits");
    const bool racechrono_mode=argc>1 && !std::strcmp(argv[1],"--racechrono");
    const bool settings_save=argc>1 && !std::strcmp(argv[1],"--settings-save");
    const bool save_exits=argc>1 && !std::strcmp(argv[1],"--save-exits");
    const bool reset_mode=argc>1 && !std::strcmp(argv[1],"--reset");
    const bool can_tile=argc>1 && !std::strcmp(argv[1],"--can-tile");
    const bool units=argc>1 && (!std::strcmp(argv[1],"--units") || psi || tempunits);
    // --layouts <folder> <index>: capture DASH and TRACK of one layout with
    // its default tiles, for visual review of every layout.
    const bool layouts_mode=argc>3 && !std::strcmp(argv[1],"--layouts");
    const int layout_index=layouts_mode ? std::atoi(argv[3]):0;
    if(layouts_mode) {
        assert(layout_index>=0 && static_cast<std::size_t>(layout_index)<kDashboardLayoutCount);
        config.dash_layout=config.track_layout=static_cast<DashboardLayout>(layout_index);
    }
    if(units) {
        config.units.pressure=psi ? PressureUnit::Psi:PressureUnit::Kpa;
        config.dash_tiles[0].parameter=ParameterId::OilPressure;
        config.dash_tiles[0].warning={true,WarningDirection::Below,900,200,0};
        if(tempunits) {
            config.units.temperature=TemperatureUnit::Fahrenheit;
            config.dash_tiles[0].parameter=ParameterId::OilTemperature;
            config.dash_tiles[0].warning={true,WarningDirection::Above,120.15f,5.15f,250};
            config.dash_tiles[0].temperature_bar={true,40.1f,75.15f,115.12f,130.3f};
        }
    }
    if(center)config.dash_layout=DashboardLayout::AnalogStyle;
    if(reset_mode) {
        config.brightness_percent=55U;
        config.dash_tiles[0].visible=false;
        config.track_tiles[0].visible=false;
    }
    ui.setDataContext(can_tile ? DataSource::Can:DataSource::Demo,
        can_tile ? CanProfileRegistry::find("bmw_ms43_stock"):nullptr);
    ui.begin(config,board);
    VehicleState state;state.reset(DataSource::Demo);state.set(ParameterId::Rpm,6840,0);
    state.set(ParameterId::Speed,137,0);
    state.set(ParameterId::OilTemperature,108,0);
    RaceChronoTelemetry racechrono;
    CompositeTelemetryView telemetry(state,racechrono);
    RuntimeDiagnostics diagnostics{};UiRuntimeStatus status{};TileWarningEngine warnings;
    ui.update(telemetry,diagnostics,status,config,warnings);ui.updateShiftLight(state,0,config.shift);
    auto* dash=lv_scr_act();
    if(layouts_mode) {
        state.set(ParameterId::Gear,3,0);state.set(ParameterId::OilPressure,4.8,0);
        state.set(ParameterId::Clt,91,0);state.set(ParameterId::Iat,32,0);
        state.set(ParameterId::Map,1.18,0);state.set(ParameterId::Lambda,.86,0);
        state.set(ParameterId::FuelPressure,4.1,0);state.set(ParameterId::BatteryVoltage,14.2,0);
        state.set(ParameterId::Tps,78,0);
        ui.update(telemetry,diagnostics,status,config,warnings);ui.updateShiftLight(state,0,config.shift);
        char name[64];
        const char* label=dashboardLayoutName(config.dash_layout);
        std::snprintf(name,sizeof(name),"%d-%s-dash",layout_index,label);
        for(char* c=name;*c;++c)if(*c==' ' || *c=='+')*c='_';
        screenshot(name,"layout-");
        if(capture_folder) {
            // Tile rectangles of this layout (every slot shown), for the web
            // page preview: [[x,y,w,h], ...] by slot.
            AppConfig probe=config;
            for(TileConfig& tile:layoutTiles(probe,PageId::Dash,probe.dash_layout))tile.visible=true;
            const TilePlacementList placements=TileEngine::placements(PageId::Dash,probe);
            char path[512];std::snprintf(path,sizeof(path),"%s/layout-%d-rects.json",capture_folder,layout_index);
            FILE* json=std::fopen(path,"w");assert(json);std::fputc('[',json);
            for(std::size_t slot=0;slot<dashboardLayoutSlotCount(probe.dash_layout);++slot) {
                for(std::size_t p=0;p<placements.count;++p)if(placements.items[p].address.slot==slot) {
                    const auto& g=placements.items[p].geometry;
                    std::fprintf(json,"%s[%d,%d,%d,%d]",slot ? ",":"",g.x,g.y,g.width,g.height);
                }
            }
            std::fputs("]\n",json);std::fclose(json);
        }
        click("TRACK");
        ui.update(telemetry,diagnostics,status,config,warnings);ui.updateShiftLight(state,0,config.shift);
        std::snprintf(name,sizeof(name),"%d-%s-track",layout_index,label);
        for(char* c=name;*c;++c)if(*c==' ' || *c=='+')*c='_';
        screenshot(name,"layout-");
        std::printf("Captured layout %d (%s)\n",layout_index,label);
        return 0;
    }
    if(reset_mode) {
        click("SETTINGS");click("SYSTEM");
        auto* system_page=lv_scr_act();
        click("RESET DASH");
        auto* confirm=button(lv_layer_top(),"CONFIRM");assert(confirm);
        clickOn(lv_layer_top(),"CONFIRM");
        assert(lv_scr_act()==system_page && button(lv_layer_top(),"CONFIRM"));
        assert(lv_obj_has_state(confirm,LV_STATE_DISABLED));
        ConfigCommitRequest request;assert(takeCommit(ui,request));
        assert(request.kind==ConfigCommitKind::Save);
        assert(request.candidate.dash_tiles[0].visible);
        assert(!request.candidate.track_tiles[0].visible);
        assert(request.candidate.brightness_percent==55U);
        ui.completeConfigCommit(request.revision,false);
        confirm=button(lv_layer_top(),"CONFIRM");assert(confirm);
        assert(!lv_obj_has_state(confirm,LV_STATE_DISABLED));

        clickOn(lv_layer_top(),"CONFIRM");assert(takeCommit(ui,request));
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(!button(lv_layer_top(),"CONFIRM"));
        assert(lv_scr_act()==system_page && config.dash_tiles[0].visible);

        click("RESET TRACK");clickOn(lv_layer_top(),"CONFIRM");
        assert(takeCommit(ui,request));
        assert(request.candidate.track_tiles[0].visible);
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(!button(lv_layer_top(),"CONFIRM"));

        click("FACTORY RESET");clickOn(lv_layer_top(),"CONFIRM");
        assert(takeCommit(ui,request));
        assert(request.kind==ConfigCommitKind::FactoryReset);
        config=AppConfig::defaults();ui.completeConfigCommit(request.revision,true);
        assert(!button(lv_layer_top(),"CONFIRM"));
        assert(find(lv_scr_act(),&lv_label_class,"SETTINGS"));
        assert(config.brightness_percent==100U);
        std::puts("DASH, TRACK and factory resets wait for persistence safely");
    } else if(save_exits) {
        auto stageBrightness=[](Ui& active_ui,AppConfig& active_config,
                                BoardDisplay& active_board) {
            click("SETTINGS");click("DISPLAY & THEME");
            auto* preset=find(lv_scr_act(),&lv_dropdown_class);assert(preset);
            lv_dropdown_set_selected(preset,1);
            lv_event_send(preset,LV_EVENT_VALUE_CHANGED,nullptr);
            assert(active_config.theme.preset==0);
            auto* slider=find(lv_scr_act(),&lv_slider_class);assert(slider);
            lv_slider_set_value(slider,35,LV_ANIM_OFF);
            lv_event_send(slider,LV_EVENT_VALUE_CHANGED,nullptr);
            lv_event_send(slider,LV_EVENT_RELEASED,nullptr);
            assert(active_config.brightness_percent==100U);
            assert(active_board.brightness_percent==35U);
        };
        ConfigCommitRequest request;

        stageBrightness(ui,config,board);
        auto* settings_page=lv_scr_act();click("< BACK");
        assert(takeCommit(ui,request));
        assert(request.candidate.theme.preset==1 && request.candidate.theme.border==6);
        ui.completeConfigCommit(request.revision,false);
        assert(lv_scr_act()==settings_page);
        assert(board.brightness_percent==100U);
        assert(button(lv_layer_top(),"EXIT WITHOUT SAVE"));
        clickOn(lv_layer_top(),"EXIT WITHOUT SAVE");
        assert(button(lv_scr_act(),"RPM & SHIFT LIGHT"));

        click("DASH");assert(lv_scr_act()==dash);
        stageBrightness(ui,config,board);
        settings_page=lv_scr_act();click("DASH");
        assert(takeCommit(ui,request));
        ui.completeConfigCommit(request.revision,false);
        assert(lv_scr_act()==settings_page);
        assert(button(lv_layer_top(),"EXIT WITHOUT SAVE"));
        clickOn(lv_layer_top(),"EXIT WITHOUT SAVE");
        assert(lv_scr_act()==dash && config.brightness_percent==100U);

        stageBrightness(ui,config,board);
        settings_page=lv_scr_act();click("TRACK");
        assert(takeCommit(ui,request));
        ui.completeConfigCommit(request.revision,false);
        assert(lv_scr_act()==settings_page);
        assert(button(lv_layer_top(),"EXIT WITHOUT SAVE"));
        clickOn(lv_layer_top(),"EXIT WITHOUT SAVE");
        assert(lv_scr_act()!=dash);
        assert(find(lv_scr_act(),&lv_label_class,"TRACK"));
        assert(config.brightness_percent==100U);
        std::puts("BACK, DASH and TRACK save failures remain recoverable");
    } else if(settings_save) {
        click("SETTINGS");click("RPM & SHIFT LIGHT");
        auto* settings_page=lv_scr_act();
        auto* scale=find(settings_page,&lv_slider_class);assert(scale);
        lv_slider_set_value(scale,9000,LV_ANIM_OFF);
        lv_event_send(scale,LV_EVENT_VALUE_CHANGED,nullptr);
        assert(config.rpm_scale_max==10000 &&
               "Settings edit leaked into live configuration before BACK");

        click("< BACK");
        assert(lv_scr_act()==settings_page &&
               "BACK rebuilt the Settings screen before persistence completed");
        auto* back=button(settings_page,"< BACK");assert(back);
        assert(lv_obj_has_state(back,LV_STATE_DISABLED));
        ConfigCommitRequest request;assert(takeCommit(ui,request));
        assert(request.candidate.rpm_scale_max==9000);
        ui.completeConfigCommit(request.revision,false);
        assert(lv_scr_act()==settings_page && config.rpm_scale_max==10000);
        assert(!lv_obj_has_state(back,LV_STATE_DISABLED));

        click("< BACK");assert(takeCommit(ui,request));
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(lv_scr_act()!=settings_page);
        assert(find(lv_scr_act(),&lv_label_class,"SETTINGS"));
        assert(config.rpm_scale_max==9000);
        std::puts("Settings BACK waits for persistence and retries safely");
    } else if(racechrono_mode) {
        click("SETTINGS");
        assert(button(lv_scr_act(),"RACECHRONO") && "SETTINGS entry is missing");
        click("RACECHRONO");
        assert(find(lv_scr_act(),&lv_label_class,"RACECHRONO"));
        assert(button(lv_scr_act(),"CONNECTION"));
        assert(button(lv_scr_act(),"CHANNELS"));
        auto* enabled=find(lv_scr_act(),&lv_switch_class);assert(enabled);
        lv_obj_update_layout(enabled);
        assert(lv_obj_get_width(enabled)>=64 && lv_obj_get_height(enabled)>=32);
        assert(find(lv_scr_act(),&lv_label_class,"BLE DISABLED"));
        assert(find(lv_scr_act(),&lv_label_class,"DATA: DISABLED"));
        assert(find(lv_scr_act(),&lv_label_class,"GPS: NO FIX"));
        assert(!find(lv_scr_act(),&lv_label_class,"DATA: ACTIVE"));
        screenshot("racechrono-disabled");

        lv_obj_add_state(enabled,LV_STATE_CHECKED);
        lv_event_send(enabled,LV_EVENT_VALUE_CHANGED,nullptr);
        status.racechrono_connection=RaceChronoConnectionState::Advertising;
        status.racechrono={};diagnostics.uptime_ms+=250U;
        ui.update(telemetry,diagnostics,status,config,warnings);
        assert(find(lv_scr_act(),&lv_label_class,"BLE: WAITING FOR APP"));
        assert(find(lv_scr_act(),&lv_label_class,"DATA: WAITING"));
        assert(find(lv_scr_act(),&lv_label_class,"GPS: NO FIX"));
        screenshot("racechrono-waiting");

        status.racechrono_connection=RaceChronoConnectionState::Connected;
        diagnostics.uptime_ms+=250U;
        ui.update(telemetry,diagnostics,status,config,warnings);
        assert(find(lv_scr_act(),&lv_label_class,"BLE: CONNECTED"));
        assert(find(lv_scr_act(),&lv_label_class,"DATA: WAITING"));
        screenshot("racechrono-connected");

        status.racechrono_connection=RaceChronoConnectionState::Active;
        status.racechrono.has_valid_packet=true;
        status.racechrono.gps_fix_type=3U;
        status.racechrono.satellites=15U;
        status.racechrono.gps_accuracy=0.8f;
        diagnostics.uptime_ms+=250U;
        ui.update(telemetry,diagnostics,status,config,warnings);
        assert(find(lv_scr_act(),&lv_label_class,"DATA: ACTIVE"));
        assert(find(lv_scr_act(),&lv_label_class,"GPS: 3D FIX"));
        screenshot("racechrono-active");

        lv_obj_clear_state(enabled,LV_STATE_CHECKED);
        lv_event_send(enabled,LV_EVENT_VALUE_CHANGED,nullptr);
        auto* enabled_label=find(lv_scr_act(),&lv_label_class,"ENABLED");
        assert(enabled_label);
        auto* enabled_row=lv_obj_get_parent(enabled_label);
        assert(lv_obj_has_flag(enabled_row,LV_OBJ_FLAG_CLICKABLE));
        lv_event_send(enabled_row,LV_EVENT_CLICKED,nullptr);
        assert(lv_obj_has_state(enabled,LV_STATE_CHECKED));

        click("CHANNELS");
        assert(find(lv_scr_act(),&lv_dropdown_class) &&
               "RaceChrono channel filter is missing");
        assert(findContaining(lv_scr_act(),"PAGE 1 / 6"));
        screenshot("racechrono-channels");
        auto* filter=find(lv_scr_act(),&lv_dropdown_class);assert(filter);
        lv_dropdown_set_selected(filter,1);
        lv_event_send(filter,LV_EVENT_VALUE_CHANGED,nullptr);
        racechrono.acceptRaw(17U,1234,1U);
        diagnostics.uptime_ms=1000U;
        ui.update(telemetry,diagnostics,status,config,warnings);
        assert(find(lv_scr_act(),&lv_label_class,"GPS speed") &&
               "Active filter did not reveal the newly active channel");
        filter=find(lv_scr_act(),&lv_dropdown_class);assert(filter);
        lv_dropdown_set_selected(filter,0);
        lv_event_send(filter,LV_EVENT_VALUE_CHANGED,nullptr);
        click("NEXT >");
        assert(findContaining(lv_scr_act(),"PAGE 2 / 6"));
        click("CONNECTION");

        enabled=find(lv_scr_act(),&lv_switch_class);assert(enabled);
        assert(!config.racechrono.enabled &&
               "RaceChrono edit leaked into live configuration before BACK");
        click("RESTART BLE");
        assert(ui.takeRaceChronoRestart());
        assert(!ui.takeRaceChronoRestart());
        click("< BACK");
        assert(find(lv_scr_act(),&lv_label_class,"RACECHRONO") &&
               "RaceChrono BACK changed screens before persistence");
        ConfigCommitRequest request;assert(takeCommit(ui,request));
        assert(request.candidate.racechrono.enabled);
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(button(lv_scr_act(),"DATA & CAN") && button(lv_scr_act(),"DISPLAY & THEME"));

        click("DASH");dash=lv_scr_act();
        auto* tile=tileObject(dash,0);
        lv_event_send(tile,LV_EVENT_LONG_PRESSED,nullptr);
        click("SELECT PARAMETER");click("RACECHRONO");
        auto* channel=findContaining(lv_scr_act(),"Current lap number");
        assert(channel && "RaceChrono picker has no selectable channels");
        auto* channel_row=lv_obj_get_parent(channel);
        assert(lv_obj_check_type(channel_row,&lv_btn_class));
        lv_event_send(channel_row,LV_EVENT_CLICKED,nullptr);
        click("SELECT");click("BACK");
        assert(takeCommit(ui,request));
        assert(request.candidate.dash_tiles[0].parameter==
               ParameterId::RcLapNumber &&
               "RaceChrono parameter was not assigned to the tile");
        std::puts("RaceChrono settings navigation, paging and staged save passed");
    } else if(can_tile) {
        auto* tile=tileObject(dash,0);
        lv_event_send(tile,LV_EVENT_LONG_PRESSED,nullptr);
        click("SELECT PARAMETER");
        choosePickerRow("FLAGS","Check engine");
        click("SELECT");click("BACK");
        ConfigCommitRequest request;assert(takeCommit(ui,request));
        assert(request.candidate.dash_tiles[0].parameter==
               ParameterId::CheckEngine);
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(lv_scr_act()==dash);
        std::puts("BMW MS43 CAN parameter picker and BACK persistence passed");
    } else if(units) {
        lv_event_send(tileObject(dash,0),LV_EVENT_LONG_PRESSED,nullptr);
        click("BACK");ConfigCommitRequest request;assert(takeCommit(ui,request));
        if(tempunits) {
            assert(request.candidate.dash_tiles[0].warning.delay_ms==250 && "Unchanged delay rounded during save");
            assert(std::fabs(request.candidate.dash_tiles[0].temperature_bar.ready_native-75.15f)<.00001f && "Unchanged temperature limit rounded during save");
            assert(std::fabs(request.candidate.dash_tiles[0].warning.threshold_native-120.15f)<.00001f);
        } else {
            assert(std::fabs(request.candidate.dash_tiles[0].warning.hysteresis_native-200)<.00001f && "Converted reset range/rounding changes an untouched warning");
            assert(std::fabs(request.candidate.dash_tiles[0].warning.threshold_native-900)<.00001f);
        }
        std::puts("Unit-aware pressure warning roundtrip passed");
    } else if(argc>1 && !std::strcmp(argv[1],"--editor")) {
        lv_event_send(tileObject(dash,0),LV_EVENT_LONG_PRESSED,nullptr);
        assert(button(lv_scr_act(),"DATA") && "Missing full-screen editor tabs");
        screenshot("data");
        assert(lv_obj_has_flag(button(lv_scr_act(),"TEMPERATURE BAR"),LV_OBJ_FLAG_HIDDEN));
        click("WARNING");
        assert(button(lv_scr_act(),"TEST WARNING"));
        screenshot("warning");
        click("TEST WARNING");assert(ui.takeWarningTest());assert(!ui.takeWarningTest());
        screenshot("warning-test");click("CLOSE TEST");
        auto* threshold=find(lv_scr_act(),&lv_spinbox_class);assert(threshold);
        lv_event_send(threshold,LV_EVENT_CLICKED,nullptr);
        assert(find(lv_scr_act(),&lv_label_class,"WARNING THRESHOLD"));
        click("1");click("2");click("0");click(".");click("0");screenshot("numeric");click("APPLY");
        assert(lv_spinbox_get_value(threshold)==1200);
        lv_event_send(threshold,LV_EVENT_CLICKED,nullptr);click("9");click("CANCEL");
        assert(lv_spinbox_get_value(threshold)==1200 && "Keypad CANCEL leaked an edit");
        auto* warning_parent=lv_obj_get_parent(threshold);
        auto* enabled=find(warning_parent,&lv_checkbox_class);assert(enabled);
        lv_obj_add_state(enabled,LV_STATE_CHECKED);
        auto* direction=find(warning_parent,&lv_dropdown_class);assert(direction);
        lv_dropdown_set_selected(direction,1);lv_event_send(direction,LV_EVENT_VALUE_CHANGED,nullptr);
        assert(lv_obj_has_state(enabled,LV_STATE_CHECKED) && "Direction change discarded pending checkbox state");
        click("DATA");click("SELECT PARAMETER");click("TEMPERATURE");screenshot("picker");click("BACK");
        auto* parameter=find(lv_scr_act(),&lv_dropdown_class);assert(parameter);
        auto options=ParameterOptions::build(DataSource::Demo,nullptr,ParameterId::Rpm);
        for(size_t i=0;i<options.count();i++)if(options.parameterAt(i)==ParameterId::OilTemperature)lv_dropdown_set_selected(parameter,i);
        lv_event_send(parameter,LV_EVENT_VALUE_CHANGED,nullptr);
        click("TEMPERATURE BAR");screenshot("temperature");
        click("DATA");screenshot("data");click("WARNING");
        auto* oil_threshold=find(lv_scr_act(),&lv_spinbox_class);
        auto* oil_parent=lv_obj_get_parent(oil_threshold);
        auto* oil_direction=find(oil_parent,&lv_dropdown_class);lv_dropdown_set_selected(oil_direction,0);lv_event_send(oil_direction,LV_EVENT_VALUE_CHANGED,nullptr);
        lv_spinbox_set_value(oil_threshold,1200);
        // RESET is the second spinbox in the warning panel.
        unsigned count=0;
        for(uint32_t i=0;i<lv_obj_get_child_cnt(oil_parent);i++) {
            auto* child=lv_obj_get_child(oil_parent,i);
            if(lv_obj_check_type(child,&lv_spinbox_class) && ++count==2)lv_spinbox_set_value(child,1150);
        }
        lv_obj_add_state(find(oil_parent,&lv_checkbox_class),LV_STATE_CHECKED);
        click("DATA");click("WARNING");screenshot("warning");
        click("CANCEL");assert(lv_scr_act()==dash);
        ConfigCommitRequest request;assert(!takeCommit(ui,request));
        click("SETTINGS");click("RPM & SHIFT LIGHT");
        assert(find(lv_scr_act(),&lv_label_class,"RPM SCALE MAX"));
        ui.update(telemetry,diagnostics,status,config,warnings);
        assert(find(lv_scr_act(),&lv_label_class,"FLASH ENABLED") && "Flash enable switch is missing");
        // The tachometer bar is the shift light: the 12-LED fill maximum has
        // no control any more, the bar uses four RPM sliders.
        assert(!find(lv_scr_act(),&lv_label_class,"12-LED FILL MAX") && "Obsolete 12-LED fill maximum is back");
        assert(countType(lv_scr_act(),&lv_slider_class)==4 && "RPM settings must expose four sliders");
        assert(!findContaining(lv_scr_act(),"UI updates:") && "Runtime diagnostics overwrite RPM status");
        assert(find(lv_scr_act(),&lv_label_class,"Tachometer bar: white, yellow from YELLOW FROM, red from RED FROM"));
        screenshot("rpm");
        click("7000 RPM");click("6");click("8");click("0");click("0");click("APPLY");
        assert(config.shift.red_rpm==7000 && "RED FROM edit leaked before saving");
        click("10000 RPM");click("8");click("0");click("0");click("0");click("APPLY");
        assert(config.rpm_scale_max==10000 && config.shift.flash_rpm==7500);
        click("TRACK");assert(lv_scr_act()!=dash);assert(takeCommit(ui,request));
        assert(request.candidate.rpm_scale_max==8000 && request.candidate.shift.red_rpm==6800);
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(lv_scr_act()!=dash && find(lv_scr_act(),&lv_label_class,"TRACK"));
        std::puts("Tabbed editor cancel and unified RPM navigation passed");
    } else if(argc==1 || track) {
        if(track) { click("TRACK");dash=lv_scr_act(); }
        click("SETTINGS");click("LAYOUTS & TILES");
        auto* dropdown=find(lv_scr_act(),&lv_dropdown_class);assert(dropdown);
        if(track) {
            auto* parent=lv_obj_get_parent(dropdown);
            for(uint32_t i=0;i<lv_obj_get_child_cnt(parent);++i) {
                auto* child=lv_obj_get_child(parent,i);
                if(child!=dropdown && lv_obj_check_type(child,&lv_dropdown_class)) { dropdown=child;break; }
            }
        }
        lv_dropdown_set_selected(dropdown,4);lv_event_send(dropdown,LV_EVENT_VALUE_CHANGED,nullptr);
        click(track ? "TRACK":"DASH");assert(lv_scr_act()!=dash);
        ConfigCommitRequest request;assert(takeCommit(ui,request));
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(lv_scr_act()==dash);
        // Assert before any scheduled Ui::update: the first visible screen must be Strip.
        assert(lv_obj_get_width(lv_obj_get_child(dash,1))==784 && "First visible frame still uses the old layout");
        assert(find(dash,&lv_label_class,"6840") && "RPM missing from first frame");
        std::puts("Layout return first-frame test passed");
    } else if(argc>1 && !std::strcmp(argv[1],"--retry")) {
        auto* tile=tileObject(dash,0);lv_event_send(tile,LV_EVENT_LONG_PRESSED,nullptr);
        auto* editor=lv_scr_act();auto* visible=find(editor,&lv_checkbox_class);lv_obj_clear_state(visible,LV_STATE_CHECKED);
        click("BACK");ConfigCommitRequest request;assert(takeCommit(ui,request));
        ui.completeConfigCommit(request.revision,false);
        assert(lv_scr_act()==editor && config.dash_tiles[0].visible);
        assert(!lv_obj_has_state(button(editor,"BACK"),LV_STATE_DISABLED));
        assert(button(editor,"EXIT WITHOUT SAVE"));
        click("EXIT WITHOUT SAVE");
        assert(lv_scr_act()==dash && config.dash_tiles[0].visible);
        lv_event_send(tile,LV_EVENT_LONG_PRESSED,nullptr);
        editor=lv_scr_act();visible=find(editor,&lv_checkbox_class);
        lv_obj_clear_state(visible,LV_STATE_CHECKED);
        click("BACK");assert(takeCommit(ui,request));config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(lv_scr_act()==dash && !config.dash_tiles[0].visible);
        std::puts("Failed tile save can be discarded or retried transactionally");
    } else if(center) {
        auto* tile=tileObject(dash,6); // configurable Analog slot 6
        lv_event_send(tile,LV_EVENT_LONG_PRESSED,nullptr);
        assert(find(lv_scr_act(),&lv_label_class,"TILE SETTINGS"));
        click("SELECT PARAMETER");
        choosePickerRow("ENGINE","Vehicle speed");
        click("SELECT");click("BACK");
        ConfigCommitRequest request;assert(takeCommit(ui,request));
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(activeTiles(config,PageId::Dash)[6].parameter==ParameterId::Speed);
        assert(find(tile,&lv_label_class,"137") && "Analog center shows old RPM after saving SPEED");
        std::puts("Analog center long-press, parameter choice and first-frame save test passed");
    } else {
        // Open the real first tile through its registered long-press event.
        auto* tile=tileObject(dash,0);
        lv_event_send(tile,LV_EVENT_LONG_PRESSED,nullptr);
        assert(find(lv_scr_act(),&lv_label_class,"TILE SETTINGS"));
        auto* visible=find(lv_scr_act(),&lv_checkbox_class);assert(visible);
        lv_obj_clear_state(visible,LV_STATE_CHECKED);
        click("BACK");ConfigCommitRequest request;assert(takeCommit(ui,request));
        config=request.candidate;ui.completeConfigCommit(request.revision,true);
        assert(lv_scr_act()==dash);
        assert(lv_obj_has_flag(tile,LV_OBJ_FLAG_HIDDEN) && "Saved tile visibility applied after screen return");
        std::puts("Tile-save return first-frame test passed");
    }
}

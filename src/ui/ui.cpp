#include "ui.h"
#include "ecu/can_pair.h"
#include "logging/large_alloc.h"
#include <cstdio>
#include <cstring>
#include <new>
#include "board/hardware_profile.h"
#include "ecu/can_profile_registry.h"
#include "ui/tile_engine.h"
#include "ui/parameter_options.h"
#include "ui/ui_theme.h"
#include "ui/editor_widgets.h"
#include "telemetry/parameter_registry.h"
#include "ui/unit_presenter.h"
#include "ui/dashboard_layout.h"
#include "ui/navigation_icon.h"
#include "ui/navigation_view.h"
Ui* Ui::instance_ = nullptr;
namespace {
lv_obj_t* makeLabel(lv_obj_t* parent, const char* text, int x, int y,
                    const lv_font_t* font, lv_color_t color) {
    lv_obj_t* object = lv_label_create(parent);
    lv_label_set_text(object, text); lv_obj_set_pos(object, x, y);
    lv_obj_set_style_text_font(object, font, 0);
    lv_obj_set_style_text_color(object, color, 0); return object;
}
const char* canStatusText(CanStatus status) {
    switch (status) {
        case CanStatus::Disabled: return "DISABLED";
        case CanStatus::Waiting: return "WAITING";
        case CanStatus::Online: return "ONLINE";
        case CanStatus::Offline: return "OFFLINE";
        case CanStatus::InitFailed: return "INIT FAILED";
    }
    return "UNKNOWN";
}
lv_obj_t* makeButton(lv_obj_t* parent, const char* text, int x, int y,
                     int width, int height, lv_event_cb_t callback,
                     void* user_data = nullptr) {
    lv_obj_t* button = lv_btn_create(parent);
    EditorWidgets::buttonStyle(button);
    lv_obj_set_pos(button, x, y); lv_obj_set_size(button, width, height);
    lv_obj_add_event_cb(button, callback, LV_EVENT_CLICKED, user_data);
    lv_obj_t* caption = lv_label_create(button); lv_label_set_text(caption, text);
    lv_obj_center(caption); return button;
}
lv_obj_t* makeSpinbox(lv_obj_t* parent, int x, int y, int width,
                      int32_t minimum, int32_t maximum, int32_t value,
                      uint8_t digits, uint8_t separator = 0U) {
    lv_obj_t* box = lv_spinbox_create(parent);
    lv_obj_set_pos(box, x, y); lv_obj_set_size(box, width, 38);
    lv_obj_set_style_bg_color(box,UiTheme::panel(),0);
    lv_obj_set_style_text_color(box,UiTheme::text(),0);
    lv_obj_set_style_border_color(box,UiTheme::border(),0);
    lv_obj_set_style_border_width(box,1,0);
    lv_obj_set_style_radius(box,9,0);
    lv_obj_set_style_bg_color(box,UiTheme::accent(),LV_PART_CURSOR);
    lv_obj_set_style_text_color(box,UiTheme::background(),LV_PART_CURSOR);
    lv_spinbox_set_range(box, minimum, maximum);
    lv_spinbox_set_digit_format(box, digits, separator);
    lv_spinbox_set_value(box, value); return box;
}
void makeStepper(lv_obj_t* parent, lv_obj_t* spinbox, int x, int y,
                 int button_width = 60) {
    makeButton(parent, "-", x, y, button_width, 34,
               Ui::spinDecreaseEvent, spinbox);
    makeButton(parent, "+", x + button_width + 6, y, button_width, 34,
               Ui::spinIncreaseEvent, spinbox);
}
#include "ui/settings_actions.h"

lv_obj_t* makeSettingsCard(lv_obj_t* parent, const char* title,
                           int x, int y, int width, int height,
                           lv_event_cb_t callback, void* user_data) {
    lv_obj_t* button = makeButton(parent, title, x, y, width, height,
                                  callback, user_data);
    lv_obj_set_style_bg_color(button, UiTheme::panel(), 0);
    lv_obj_set_style_border_color(button, UiTheme::border(), 0);
    lv_obj_set_style_border_width(button, 1, 0);
    lv_obj_set_style_radius(button, 10, 0);
    lv_obj_t* caption = lv_obj_get_child(button, 0);
    lv_obj_set_width(caption, width - 20);
    lv_label_set_long_mode(caption, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(caption, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(caption);
    return button;
}
}  // namespace
void Ui::styleScreen(lv_obj_t* screen) {
    lv_obj_set_style_bg_color(screen, UiTheme::background(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(screen, UiTheme::text(), 0);
    lv_obj_clear_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
}
void Ui::begin(AppConfig& config, BoardDisplay& board) {
    UiTheme::current=config.theme;
    instance_ = this; config_ = &config; board_ = &board;
    settings_draft_ = config;
    createDataPage(Page::Dash, config); createDataPage(Page::Track, config);
    board.setSoftwareBrightness(config.brightness_percent);
    update_policy_.takeLayoutDirty();
    load(Page::Dash);
}

void Ui::setDataContext(DataSource source, const CanProfile* profile) {
    if (!latest_chassis_) latest_chassis_ = createLarge<VehicleState>();
    if (!latest_ecu_) latest_ecu_ = createLarge<VehicleState>();
    active_source_ = source;
    active_profile_ = profile;
    capabilities_ = ParameterCapabilities::forSource(source, profile);
    update_policy_.markLayoutDirty();
}
void Ui::createDataPage(Page page, const AppConfig& config) {
    lv_obj_t*& screen = page == Page::Dash ? dash_ : track_;
    screen = lv_obj_create(nullptr); styleScreen(screen);
    (page == Page::Dash ? dash_shift_ : track_shift_).create(screen);
    (page == Page::Dash ? dash_rpm_ : track_rpm_).create(screen);
    (page == Page::Dash ? dash_band_ : track_band_).create(screen);
    if (page == Page::Dash) {
        for (std::size_t i = 0U; i < dash_tiles_.size(); ++i)
            dash_tiles_[i].create(screen, {PageId::Dash, static_cast<uint8_t>(i)}, tileEvent);
    } else {
        for (std::size_t i = 0U; i < track_tiles_.size(); ++i)
            track_tiles_[i].create(screen, {PageId::Track, static_cast<uint8_t>(i)}, tileEvent);
    }
    createNavigation(screen, page); applyLayout(page, config);
}
void Ui::createNavigation(lv_obj_t* parent, Page active) {
    createNavigationView(parent,static_cast<int>(active),navEvent);
}
void Ui::applyLayout(Page page, const AppConfig& config) {
    UiTheme::current=config.theme;
    auto* screen=page==Page::Dash?dash_:track_;
    styleScreen(screen);
    refreshNavigationTheme(screen);
    const PageId id = page == Page::Dash ? PageId::Dash : PageId::Track;
    const auto layout = selectedLayout(config, id);
    const auto tiles = activeTiles(config, id);
    (page == Page::Dash ? dash_shift_ : track_shift_).apply(layout, config.rpm_scale_max);
    (page == Page::Dash ? dash_rpm_ : track_rpm_).apply(layout, config.rpm_scale_max);
    (page == Page::Dash ? dash_band_ : track_band_).apply(layout);
    // Fill the band on the next update instead of up to 250 ms later.
    band_refresh_ms_ = latest_state_ms_ - 250U;
    TileView::setTrendWindowSeconds(config.trend_window_s);
    const TilePlacementList placements = TileEngine::placements(id, config);
    if (page == Page::Dash) {
        for (TileView& tile : dash_tiles_) tile.hide();
        for (std::size_t i = 0U; i < placements.count; ++i) {
            const TilePlacement& p = placements.items[i];
            dash_tiles_[p.address.slot].apply(tiles[p.address.slot], p.geometry);
        }
    } else {
        for (TileView& tile : track_tiles_) tile.hide();
        for (std::size_t i = 0U; i < placements.count; ++i) {
            const TilePlacement& p = placements.items[i];
            track_tiles_[p.address.slot].apply(tiles[p.address.slot], p.geometry);
        }
    }
}
void Ui::clearSettingsWidgets() {
    picker_={};
    numeric_binding_count_=0;
    destroyLoggingPage();
    destroyCustomProfilePage();
    rpm_preview_blocks_.fill(nullptr);
    settings_status_ = nullptr;
    monitor_header_ = nullptr;
    odometer_value_ = nullptr;
    odometer_status_ = nullptr;
    odometer_field_ = nullptr;
    odometer_source_.fill(nullptr);
    odometer_fallback_ = nullptr;
    trip_value_.fill(nullptr);
    trip_detail_.fill(nullptr);
    odometer_correction_ = nullptr;
    warning_sound_ = nullptr;
    settings_message_ = nullptr;
    settings_back_ = nullptr;
    brightness_slider_ = nullptr;
    brightness_value_ = nullptr;
    trend_window_dropdown_ = nullptr;
    source_dropdown_ = nullptr;
    bitrate_dropdown_ = nullptr;
    can_timeout_ = nullptr;
    racechrono_enabled_ = nullptr;
    racechrono_ble_status_ = nullptr;
    racechrono_data_status_ = nullptr;
    racechrono_gps_status_ = nullptr;
    racechrono_packets_ = nullptr;
    racechrono_active_ = nullptr;
    racechrono_satellites_ = nullptr;
    racechrono_accuracy_ = nullptr;
    racechrono_channel_names_.fill(nullptr);
    racechrono_channel_states_.fill(nullptr);
    racechrono_channel_values_.fill(nullptr);
    racechrono_previous_page_ = nullptr;
    racechrono_next_page_ = nullptr;
    racechrono_page_number_ = nullptr;
    shift_start_ = nullptr;
    shift_red_ = nullptr;
    shift_flash_ = nullptr;
    shift_max_ = nullptr;
    shift_flash_enabled_ = nullptr;
    shift_start_value_ = nullptr;
    shift_red_value_ = nullptr;
    shift_flash_value_ = nullptr;
    shift_max_value_ = nullptr;
    temp_unit_ = nullptr;
    pressure_unit_ = nullptr;
    speed_unit_ = nullptr;
    mixture_unit_ = nullptr;
    dash_layout_dropdown_ = nullptr;
    track_layout_dropdown_ = nullptr;
    rpm_scale_slider_ = nullptr;
    rpm_scale_value_ = nullptr;
    layout_labels_.fill(nullptr);
    layout_slots_.fill(0U);
}

lv_obj_t* Ui::createSettingsPanel(const char* title) {
    auto* heading=makeLabel(settings_,title,0,0,&lv_font_montserrat_24,UiTheme::text());
    lv_obj_align(heading,LV_ALIGN_TOP_MID,0,20);
    settings_message_ = makeLabel(settings_, settings_feedback_, 660, 27,
                                  &lv_font_montserrat_12,
                                  UiTheme::yellow());
    lv_obj_t* panel = lv_obj_create(settings_);
    lv_obj_set_pos(panel, 16, 66);
    lv_obj_set_size(panel, 768, 348);
    lv_obj_set_style_bg_color(panel, UiTheme::background(), 0);
    lv_obj_set_style_border_width(panel, 0, 0);
    lv_obj_set_style_pad_all(panel, 0, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
    return panel;
}

void Ui::showSettings(SettingsCategory category) {
    UiTheme::current=config_->theme;
    settings_flow_.open(category);
    clearSettingsWidgets();
    lv_obj_t* previous = settings_;
    settings_ = lv_obj_create(nullptr);
    styleScreen(settings_);
    lv_obj_t* panel = createSettingsPanel(
        category == SettingsCategory::Home ? "SETTINGS" :
        category == SettingsCategory::Display ? "DISPLAY & THEME" :
        category == SettingsCategory::DataCan ? "DATA & CAN" :
        category == SettingsCategory::RaceChrono ? "RACECHRONO" :
        category == SettingsCategory::ShiftLight ? "RPM & SHIFT LIGHT" :
        category == SettingsCategory::Units ? "UNITS & TRIP" :
        category == SettingsCategory::Layouts ? "LAYOUTS & TILES" :
        category == SettingsCategory::Odometer ? "ODOMETER & TRIP" :
        category == SettingsCategory::Logging ? "LOGGING" :
        category == SettingsCategory::Sources ? "CAN SOURCES" :
        category == SettingsCategory::Monitor ? "CAN MONITOR" :
        category == SettingsCategory::CanMapping ? "CAN RX IDs" :
        category == SettingsCategory::CustomProfile ? "CUSTOM CAN PROFILE" : "SYSTEM");
    if (category != SettingsCategory::Home) {
        // CUSTOM PROFILE returns to DATA & CAN; an unsaved draft is dropped.
        settings_back_ = category == SettingsCategory::CustomProfile || category == SettingsCategory::CanMapping ||
            category == SettingsCategory::Sources || category == SettingsCategory::Monitor ||
            category == SettingsCategory::Odometer
            ? makeButton(settings_, "< BACK", 20, 10, 124, 46, settingsCategoryEvent,
                         reinterpret_cast<void*>(static_cast<intptr_t>(category==SettingsCategory::Odometer ? SettingsCategory::Units : SettingsCategory::DataCan)))
            : makeButton(settings_, "< BACK", 20, 10, 124, 46,
                         category == SettingsCategory::RaceChrono
                             ? raceChronoBackEvent : settingsBackEvent);
    }
    if(settings_back_) {
        lv_obj_set_style_text_color(settings_back_,UiTheme::accent(),0);
        lv_obj_set_style_border_color(settings_back_,UiTheme::accent(),0);
    }
    if (category == SettingsCategory::Home) createSettingsHome(panel);
    if (category == SettingsCategory::Display) createDisplaySettings(panel);
    if (category == SettingsCategory::DataCan) createDataCanSettings(panel);
    if (category == SettingsCategory::CanMapping) createCanMapping(panel);
    if (category == SettingsCategory::Sources) createSources(panel);
    if (category == SettingsCategory::Monitor) createMonitor(panel);
    if (category == SettingsCategory::RaceChrono)
        createRaceChronoSettings(panel);
    if (category == SettingsCategory::ShiftLight) createShiftSettings(panel);
    if (category == SettingsCategory::Units) createUnitSettings(panel);
    if (category == SettingsCategory::Layouts) createLayoutSettings(panel);
    if (category == SettingsCategory::System) createSystemSettings(panel);
    if (category == SettingsCategory::Odometer) createOdometerSettings(panel);
    if (category == SettingsCategory::Logging) createLoggingSettings(panel);
    if (category == SettingsCategory::CustomProfile) createCustomProfileSettings(panel);
    createNavigation(settings_, Page::Settings);
    lv_scr_load(settings_);
    if (previous && previous != settings_) lv_obj_del_async(previous);
    update_policy_.setInteractionActive(false);
}

void Ui::createSettingsHome(lv_obj_t* panel) {
    struct Entry { SettingsCategory category; const char* title; const char* detail; };
    constexpr Entry items[] = {
        {SettingsCategory::Display,"DISPLAY & THEME","Brightness, colors and trends"},
        {SettingsCategory::Layouts,"LAYOUTS & TILES","DASH and TRACK presets"},
        {SettingsCategory::DataCan,"DATA & CAN","Sources, profiles and monitor"},
        {SettingsCategory::ShiftLight,"RPM & SHIFT LIGHT","Scale, thresholds and flash"},
        {SettingsCategory::Logging,"LOGGING","Recording, triggers and channels"},
        {SettingsCategory::RaceChrono,"RACECHRONO","Connection and live channels"},
        {SettingsCategory::Units,"UNITS & TRIP","Measurement units and odometer"},
        {SettingsCategory::System,"SYSTEM","Device, warning sound and reset"}
    };
    for (int i=0;i<8;i++) {
        const auto& item=items[i];
        auto* card=makeSettingsCard(panel,item.title,4+(i%2)*384,2+(i/2)*87,376,80,
            settingsCategoryEvent,reinterpret_cast<void*>(static_cast<intptr_t>(item.category)));
        auto* title=lv_obj_get_child(card,0);
        lv_obj_set_style_text_font(title,&lv_font_montserrat_16,0);
        lv_obj_set_style_text_color(title,UiTheme::text(),0);
        lv_obj_set_style_text_align(title,LV_TEXT_ALIGN_LEFT,0);
        lv_obj_set_style_pad_all(card,0,0);
        lv_obj_align(title,LV_ALIGN_TOP_LEFT,18,15);
        makeLabel(card,item.detail,18,45,&lv_font_montserrat_12,UiTheme::muted());
        makeLabel(card,">",338,25,&lv_font_montserrat_24,UiTheme::accent());
    }
}

void Ui::refreshThemePreview() {
    const auto& t=settingsConfig().theme;
    lv_dropdown_set_selected(themeSelectors_[0],t.preset);
    for(unsigned i=0;i<4;i++){
        auto* button=themeSelectors_[i+1];
        auto* caption=lv_obj_get_child(button,0);
        lv_label_set_text_fmt(caption,"#%06X",unsigned(t.color(i)));
        lv_obj_set_style_bg_color(lv_obj_get_child(button,1),lv_color_hex(t.color(i)),0);
    }
    lv_obj_set_style_bg_color(themePreview_,lv_color_hex(t.color(0)),0);
    lv_obj_set_style_bg_color(themeTile_,lv_color_hex(t.color(1)),0);
    lv_obj_set_style_border_color(themeTile_,lv_color_hex(t.color(2)),0);
    lv_obj_set_style_text_color(themeLabel_,lv_color_hex(t.color(3)),0);
}

void Ui::themeEvent(lv_event_t* event) {
    auto* ui=instance_;
    if(!ui || ui->pending_settings_exit_) return;
    auto* candidate=ui->draftCandidate(ui->settings_draft_);
    if(!candidate) return;
    auto& t=candidate->theme;
    auto* target=lv_event_get_target(event);
    if(lv_event_get_code(event)==LV_EVENT_CLICKED) t={};
    else if(target==ui->themeSelectors_[0]) {
        unsigned index=lv_dropdown_get_selected(target);
        if(index==DisplayTheme::custom) t.preset=index;
        else t=DisplayTheme::make(index);
    }
    if(ui->stageSettings(*candidate,false)) ui->refreshThemePreview();
}

void Ui::createDisplaySettings(lv_obj_t* panel) {
    const AppConfig& settings = settingsConfig();
    makeLabel(panel, "Brightness", 12, 21, &lv_font_montserrat_14,
              UiTheme::text());
    brightness_slider_ = lv_slider_create(panel);
    lv_obj_set_pos(brightness_slider_, 164, 21);
    lv_obj_set_size(brightness_slider_, 480, 20);
    lv_obj_set_style_bg_color(brightness_slider_,UiTheme::border(),LV_PART_MAIN);
    lv_obj_set_style_bg_color(brightness_slider_,UiTheme::accent(),LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(brightness_slider_,UiTheme::accent(),LV_PART_KNOB);
    lv_slider_set_range(brightness_slider_, 20, 100);
    lv_slider_set_value(brightness_slider_, settings.brightness_percent,
                        LV_ANIM_OFF);
    brightness_value_ = makeLabel(panel, "", 685, 21,
                                  &lv_font_montserrat_14, UiTheme::accent());
    char value[12];
    std::snprintf(value, sizeof(value), "%u%%",
                  static_cast<unsigned>(settings.brightness_percent));
    lv_label_set_text(brightness_value_, value);
    lv_obj_add_event_cb(brightness_slider_, settingsEvent,
                        LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(BrightnessPreview));
    lv_obj_add_event_cb(brightness_slider_, settingsEvent, LV_EVENT_RELEASED,
                        reinterpret_cast<void*>(BrightnessCommit));
    lv_obj_add_event_cb(brightness_slider_, settingsEvent, LV_EVENT_PRESS_LOST,
                        reinterpret_cast<void*>(BrightnessCommit));
    lv_obj_add_event_cb(brightness_slider_, settingsEvent, LV_EVENT_PRESSED,
                        reinterpret_cast<void*>(BrightnessPreview));
    constexpr const char* labels[]={"PRESET","BACKGROUND","TILE FILL","BORDER","ACCENT"};
    for(int i=0;i<5;i++){
        const int x=i==0?12:(i%2?12:230);
        const int y=i==0?66:(i<3?146:226);
        makeLabel(panel,labels[i],x,y,&lv_font_montserrat_12,UiTheme::muted());
        if(i){
            auto* b=themeSelectors_[i]=makeSettingsCard(panel,"",x,y+18,206,46,colorEvent,
                reinterpret_cast<void*>(intptr_t(i)));
            lv_obj_set_style_pad_all(b,0,0);
            auto* chip=lv_obj_create(b);
            lv_obj_set_size(chip,32,28);
            lv_obj_align(chip,LV_ALIGN_LEFT_MID,10,0);
            lv_obj_set_style_radius(chip,5,0);
            lv_obj_set_style_border_width(chip,1,0);
            lv_obj_clear_flag(chip,LV_OBJ_FLAG_CLICKABLE|LV_OBJ_FLAG_SCROLLABLE);
            makeLabel(b,">",178,13,&lv_font_montserrat_16,UiTheme::accent());
            continue;
        }
        auto* d=themeSelectors_[i]=lv_dropdown_create(panel);
        lv_obj_set_pos(d,x,y+18);
        lv_obj_set_size(d,206,46);
        EditorWidgets::darkDropdown(d);
        lv_dropdown_clear_options(d);
        for(unsigned j=0;j<5;j++)
            lv_dropdown_add_option(d,DisplayTheme::names[j],LV_DROPDOWN_POS_LAST);
        lv_obj_add_event_cb(d,themeEvent,LV_EVENT_VALUE_CHANGED,nullptr);
    }
    makeSettingsCard(panel,"RESET COLORS",230,84,206,46,themeEvent,nullptr);
    themePreview_=lv_obj_create(panel);
    lv_obj_set_pos(themePreview_,454,84);
    lv_obj_set_size(themePreview_,300,206);
    lv_obj_set_style_pad_all(themePreview_,0,0);
    lv_obj_set_style_border_width(themePreview_,1,0);
    lv_obj_set_style_border_color(themePreview_,UiTheme::muted(),0);
    themeTile_=lv_obj_create(themePreview_);
    lv_obj_set_pos(themeTile_,34,22);
    lv_obj_set_size(themeTile_,230,116);
    lv_obj_set_style_pad_all(themeTile_,0,0);
    lv_obj_set_style_border_width(themeTile_,2,0);
    auto* caption=makeLabel(themeTile_,"OIL TEMP",0,0,&lv_font_montserrat_14,UiTheme::muted());
    lv_obj_align(caption,LV_ALIGN_TOP_MID,0,15);
    auto* valueLabel=makeLabel(themeTile_,"108",0,0,&lv_font_montserrat_48,UiTheme::text());
    lv_obj_align(valueLabel,LV_ALIGN_CENTER,0,11);
    themeLabel_=makeLabel(themePreview_,"DASH",0,0,&lv_font_montserrat_20,UiTheme::accent());
    lv_obj_align(themeLabel_,LV_ALIGN_BOTTOM_MID,0,-22);
    refreshThemePreview();
    makeLabel(panel,"ENDURANCE TREND",12,316,&lv_font_montserrat_12,UiTheme::muted());
    trend_window_dropdown_ = lv_dropdown_create(panel);
    EditorWidgets::darkDropdown(trend_window_dropdown_);
    lv_obj_set_pos(trend_window_dropdown_,230,302);
    lv_obj_set_size(trend_window_dropdown_, 160, 44);
    lv_dropdown_set_options(trend_window_dropdown_, "5 s\n10 s\n15 s\n20 s");
    const uint16_t window = settings.trend_window_s;
    lv_dropdown_set_selected(trend_window_dropdown_,
        window == 5U ? 0 : window == 10U ? 1 : window == 20U ? 3 : 2);
    lv_obj_add_event_cb(trend_window_dropdown_, settingsEvent, LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(TrendWindowChanged));
}

void Ui::createDataCanSettings(lv_obj_t* panel) {
    const AppConfig& settings = settingsConfig();
    makeLabel(panel, "SOURCE", 24, 26, &lv_font_montserrat_12,
              UiTheme::muted());
    source_dropdown_ = lv_dropdown_create(panel);
    EditorWidgets::darkDropdown(source_dropdown_);
    lv_obj_set_pos(source_dropdown_, 24, 48);
    lv_obj_set_size(source_dropdown_, 160, 44);
    lv_dropdown_set_options(source_dropdown_, "DEMO\nCAN");
    lv_dropdown_set_selected(source_dropdown_,
                             settings.data_source == DataSource::Can ? 1 : 0);
    lv_obj_add_event_cb(source_dropdown_, settingsEvent,
                        LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(SourceChanged));

    makeLabel(panel, "CHASSIS / ECU", 208, 26, &lv_font_montserrat_12, UiTheme::muted());
    makeButton(panel,"SOURCES",208,48,160,44,settingsCategoryEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::Sources)));
    const auto* ecu = CanProfileRegistry::find(settings.can.profile_id.data());
    const auto* chassis = CanProfileRegistry::find(settings.bus.chassis.data());
    char summary[112];
    std::snprintf(summary,sizeof(summary),"%s  /  %s%s",chassis ? chassis->name : "OFF",
                  ecu ? ecu->name : "OFF",ecu && ecu->uds ? "  TX" : "");
    auto* profiles=makeLabel(panel,summary,110,105,&lv_font_montserrat_12,UiTheme::text());
    lv_obj_set_width(profiles,470);
    lv_label_set_long_mode(profiles,LV_LABEL_LONG_DOT);

    makeLabel(panel, "BITRATE", 392, 26, &lv_font_montserrat_12,
              UiTheme::muted());
    bitrate_dropdown_ = lv_dropdown_create(panel);
    EditorWidgets::darkDropdown(bitrate_dropdown_);
    lv_obj_set_pos(bitrate_dropdown_, 392, 48);
    lv_obj_set_size(bitrate_dropdown_, 180, 44);
    lv_dropdown_set_options(bitrate_dropdown_,
                            "125 kbit/s\n250 kbit/s\n500 kbit/s\n1000 kbit/s");
    const uint16_t bitrate_index = settings.can.bitrate == 125000U ? 0U :
        (settings.can.bitrate == 250000U ? 1U :
        (settings.can.bitrate == 500000U ? 2U : 3U));
    lv_dropdown_set_selected(bitrate_dropdown_, bitrate_index);
    lv_obj_add_event_cb(bitrate_dropdown_, settingsEvent,
                        LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(BitrateChanged));

    makeLabel(panel, "TIMEOUT MS", 598, 26, &lv_font_montserrat_12,
              UiTheme::muted());
    can_timeout_ = makeSpinbox(panel, 598, 48, 140, 100, 5000,
                               settings.can.timeout_ms, 4);
    lv_spinbox_set_step(can_timeout_, 100);
    makeButton(panel, "-", 598, 98, 64, 38, settingsEvent,
               reinterpret_cast<void*>(TimeoutDecrease));
    makeButton(panel, "+", 674, 98, 64, 38, settingsEvent,
               reinterpret_cast<void*>(TimeoutIncrease));
    // The switch is read from the event target: no extra Ui member.
    makeLabel(panel, "CAN ACK", 24, 112, &lv_font_montserrat_12,
              UiTheme::muted());
    lv_obj_t* ack = lv_switch_create(panel);
    EditorWidgets::switchStyle(ack);
    lv_obj_set_pos(ack, 24, 132);
    lv_obj_set_size(ack, 64, 32);
    if (settings.can_ack) lv_obj_add_state(ack, LV_STATE_CHECKED);
    lv_obj_add_event_cb(ack, settingsEvent, LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(CanAckChanged));
    makeLabel(panel, "Only when the ECU is alone on the bus (bench, ECU-only harness)",
              100, 140, &lv_font_montserrat_12, UiTheme::muted());
    auto* statusBox=EditorWidgets::panel(panel,12,175,744,96);
    lv_obj_set_style_bg_color(statusBox,UiTheme::panel(),0);
    lv_obj_set_style_border_color(statusBox,UiTheme::border(),0);
    lv_obj_set_style_border_width(statusBox,1,0);
    lv_obj_set_style_radius(statusBox,10,0);
    settings_status_ = makeLabel(panel, "", 26, 186,
                                 &lv_font_montserrat_14, UiTheme::muted());
    makeButton(panel, "MONITOR", 24, 280, 220, 52, settingsCategoryEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::Monitor)));
    makeButton(panel, "CAN RX IDs", 274, 280, 220, 52, settingsCategoryEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::CanMapping)));
    makeButton(panel, "CUSTOM PROFILE", 524, 280, 220, 52, settingsCategoryEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::CustomProfile)));

}


void Ui::createSources(lv_obj_t* panel) {
    const auto& c=settingsConfig();
    auto dropdown=[panel](const char* title,int x,int y,const char* options,int selected,intptr_t code) {
        makeLabel(panel,title,x,y,&lv_font_montserrat_12,UiTheme::muted());
        auto* d=lv_dropdown_create(panel);
        EditorWidgets::darkDropdown(d);
        lv_obj_set_pos(d,x,y+20); lv_obj_set_size(d,346,48);
        lv_dropdown_set_options(d,options); lv_dropdown_set_selected(d,selected);
        lv_obj_add_event_cb(d,sourceEvent,LV_EVENT_VALUE_CHANGED,reinterpret_cast<void*>(code));
        return d;
    };
    const char* modes="Direct PT-CAN\nDirect ECU CAN\nOBD / Diagnostics (TX)\nCustom CAN";
    dropdown("CONNECTION",24,14,c.bus.mode ? modes :
        "Single (legacy)\nDirect PT-CAN\nDirect ECU CAN\nOBD / Diagnostics (TX)\nCustom CAN",
        c.bus.mode ? c.bus.mode-1 : 0,1);
    dropdown("DATA PRIORITY",394,14,"Automatic\nChassis first\nECU first",c.bus.priority,2);
    for (int side=0;side<2;++side) {
        char options[1024]="OFF";
        int pos=0, selected=0;
        for (size_t i=0;i<CanProfileRegistry::count();++i) {
            const auto* p=CanProfileRegistry::at(i);
            if (side ? !allowedEcu(p,c.bus.mode) : !chassisProfile(p)) continue;
            if (side && !c.bus.mode && std::strcmp(p->id,c.can.profile_id.data())) continue;
            const size_t used=std::strlen(options);
            std::snprintf(options+used,sizeof(options)-used,"\n%s%s",p->uds?"TX ":"",p->name);
            ++pos;
            if (!std::strcmp(p->id,side?c.can.profile_id.data():c.bus.chassis.data())) selected=pos;
        }
        auto* d=dropdown(side?"ENGINE ECU":"CHASSIS",side?394:24,104,options,selected,3+side);
        if (!side && c.bus.mode!=1 && c.bus.mode!=4) lv_obj_add_state(d,LV_STATE_DISABLED);
    }
    const auto* b=CanProfileRegistry::find(c.can.profile_id.data());
    const char* error=busError(c);
    const char* help=error ? error : stockE46(CanProfileRegistry::find(c.bus.chassis.data()),b) ?
        "Shared E46 / MS43 frames. Use one physical transmitter only." : c.bus.mode==3 || (b && b->uds) ?
        "OBD sends active diagnostic requests. Use only with a compatible ECU." :
        b && b->default_bitrate!=c.can.bitrate ?
        "Set the ECU transmitter to the same bitrate as this bus." :
        "One physical CAN bus. Never bridge separate vehicle networks.";
    makeLabel(panel,help,24,201,&lv_font_montserrat_14,error?UiTheme::yellow():UiTheme::text());
    makeButton(panel,"ECU RX IDs",24,254,220,52,settingsCategoryEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::CanMapping)));
    makeButton(panel,"MONITOR",270,254,220,52,settingsCategoryEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::Monitor)));
    makeButton(panel,"RESET SOURCES",516,254,220,52,sourceEvent,reinterpret_cast<void*>(5));
}

void Ui::sourceEvent(lv_event_t* e) {
    auto* ui=instance_;
    if (!ui) return;
    auto code=reinterpret_cast<intptr_t>(lv_event_get_user_data(e));
    if (code>=6) {
        if (code==6) { ui->monitor_channels_=!ui->monitor_channels_; ui->monitor_page_=0; }
        if (code==7 && ui->monitor_page_) --ui->monitor_page_;
        if (code==8) ++ui->monitor_page_;
        ui->showSettings(SettingsCategory::Monitor);
        return;
    }
    auto* c=ui->draftCandidate(ui->settings_draft_);
    if (!c) return;
    int pos=code==5 ? 1 : lv_dropdown_get_selected(lv_event_get_target(e));
    if (code==1 || code==5) {
        if (code==1 && c->bus.mode) ++pos;
        c->bus.mode=pos;
        std::strcpy(c->bus.chassis.data(),"none");
        std::strcpy(c->can.profile_id.data(),"none");
        c->mapping={}; c->can_ack=false;
        if (pos==1 || pos==3) c->can.bitrate=500000;
        if (code==5) c->bus.priority=0;
    } else if (code==2) c->bus.priority=pos;
    else {
        const CanProfile* p=nullptr;
        for (size_t i=0;pos && i<CanProfileRegistry::count();++i) {
            auto* next=CanProfileRegistry::at(i);
            if (code==4 && !c->bus.mode && std::strcmp(next->id,c->can.profile_id.data())) continue;
            if (code==3 ? chassisProfile(next) : allowedEcu(next,c->bus.mode))
                if (--pos==0) p=next;
        }
        auto& id=code==3 ? c->bus.chassis : c->can.profile_id;
        id.fill(0); std::strncpy(id.data(),p?p->id:"none",id.size()-1);
        if (code==4) { c->mapping={}; ui->mapping_index_=0; }
        if (std::strcmp(c->bus.chassis.data(),"none")) c->can.bitrate=500000;
        else if (p) c->can.bitrate=p->default_bitrate;
    }
    if (ui->stageSettings(*c,true)) ui->showSettings(SettingsCategory::Sources);
}

void Ui::createMonitor(lv_obj_t* panel) {
    monitor_header_=makeLabel(panel,"Reading saved CAN configuration...",22,10,&lv_font_montserrat_14,UiTheme::text());
    for (unsigned i=0;i<7;++i)
        monitor_rows_[i]=makeLabel(panel,"",24,44+30*i,&lv_font_montserrat_16,UiTheme::muted());
    makeButton(panel,"<",24,270,120,52,sourceEvent,reinterpret_cast<void*>(7));
    makeButton(panel,monitor_channels_?"FRAMES":"CHANNELS",166,270,266,52,sourceEvent,reinterpret_cast<void*>(6));
    makeButton(panel,">",454,270,120,52,sourceEvent,reinterpret_cast<void*>(8));
    makeLabel(panel,"Saved setup",603,286,&lv_font_montserrat_14,UiTheme::muted());
}

void Ui::updateMonitor(const CompositeTelemetryView& v,const CanMonitor& m,uint32_t now) {
    uint8_t ids[parameterCount()]{};
    unsigned n=0,a=0,b=0;
    for (size_t i=0;i<parameterCount();++i) {
        bool ca=v.chassis() && v.chassis()->get(ParameterId(i)).valid;
        bool cb=v.ecu() && v.ecu()->get(ParameterId(i)).valid;
        a+=ca; b+=cb;
        if (ca || cb) ids[n++]=i;
    }
    unsigned count=monitor_channels_?n:m.used;
    if (monitor_page_*7>=count) monitor_page_=0;
    char line[150];
    std::snprintf(line,sizeof(line),"Chassis %u active   |   ECU %u active   |   RX %lu   |   Extra %lu   |   %u/%u",
        a,b,(unsigned long)m.total,(unsigned long)m.overflow,monitor_page_+1,count?(count+6)/7:1);
    lv_label_set_text(monitor_header_,line);
    for (unsigned j=0;j<7;++j) {
        unsigned i=7*monitor_page_+j;
        line[0]=0;
        if (i<count && monitor_channels_) {
            auto id=ParameterId(ids[i]);
            const auto& ca=v.get(id,1); const auto& cb=v.get(id,2);
            char x[24]="--",y[24]="--";
            if (ca.valid) std::snprintf(x,sizeof(x),"%.2f",double(ca.value));
            if (cb.valid) std::snprintf(y,sizeof(y),"%.2f",double(cb.value));
            std::snprintf(line,sizeof(line),"%s     Chassis %s    ECU %s",parameterDescriptor(id).name,x,y);
        } else if (i<count) {
            const auto& r=m.rows[i];
            const char* tags[]={"Unmatched","Chassis","ECU","OBD","Shared"};
            std::snprintf(line,sizeof(line),"0x%lX %s    DLC %u    %lu Hz    RX %lu    %s%s",
                (unsigned long)r.id,r.ext?"EXT":"STD",unsigned(r.dlc),(unsigned long)r.hz(now),
                (unsigned long)r.count,tags[r.match],now-r.last>2000?"  stale":"");
        } else if (!count && !j) std::strcpy(line,"No live data. Save settings and check the CAN connection.");
        lv_label_set_text(monitor_rows_[j],line);
    }
}

void Ui::createCanMapping(lv_obj_t* panel) {
    const auto& cfg = settingsConfig();
    const auto* p = CanProfileRegistry::find(cfg.can.profile_id.data());
    if (!p || p->uds || !p->frame_count || p == CanProfileRegistry::custom()) {
        makeLabel(panel, "Choose a built-in broadcast profile first.", 24, 40,
                  &lv_font_montserrat_16, UiTheme::text());
        return;
    }
    const auto& m = cfg.mapping;
    mapping_index_ %= p->frame_count;
    const auto& frame = p->frames[mapping_index_];
    const auto id = m.resolve(frame);
    char line[100];
    std::snprintf(line, sizeof(line), "%s    Offset %c0x%lX", p->name,
                  m.offset < 0 ? '-' : '+', static_cast<unsigned long>(
                      m.offset < 0 ? -int64_t(m.offset) : m.offset));
    makeLabel(panel, line, 24, 18, &lv_font_montserrat_16, UiTheme::text());
    if (p->base_id >= 0) {
        std::snprintf(line, sizeof(line), "Base 0x%lX", static_cast<unsigned long>(p->base_id + m.offset));
        makeLabel(panel, line, 590, 18, &lv_font_montserrat_16, UiTheme::text());
    }
    auto button = [panel](const char* label, int x, int y, int width, intptr_t code) {
        makeButton(panel, label, x, y, width, 48, mappingEvent, reinterpret_cast<void*>(code));
    };
    const char* steps[] = {"-100", "-10", "-1", "+1", "+10", "+100"};
    for (int i = 0; i < 6; ++i) button(steps[i], 24 + 121*i, 54, 110, i+1);
    button("<", 24, 124, 80, 7);
    button(">", 658, 124, 80, 8);
    char target[20] = "OFF";
    if (id != CanIdMapping::Disabled)
        std::snprintf(target, sizeof(target), "0x%lX", static_cast<unsigned long>(id));
    std::snprintf(line, sizeof(line), "%u/%u    %s 0x%lX   ->   %s",
        unsigned(mapping_index_+1), unsigned(p->frame_count), frame.extended ? "EXT" : "STD",
        static_cast<unsigned long>(frame.can_id), target);
    makeLabel(panel, line, 130, 138, &lv_font_montserrat_16, UiTheme::text());
    button("FOLLOW OFFSET", 24, 190, 226, 9);
    button("DISABLE", 268, 190, 226, 10);
    button("RESET ALL", 512, 190, 226, 11);
    makeLabel(panel, "Steps in HEX. Set individual fixed IDs in Web Config.", 24, 258,
              &lv_font_montserrat_14, UiTheme::muted());
    makeLabel(panel, "Changes are saved on exit.", 24, 292, &lv_font_montserrat_14, UiTheme::muted());
}

void Ui::mappingEvent(lv_event_t* event) {
    auto* ui = instance_;
    if (!ui) return;
    auto* cfg = ui->draftCandidate(ui->settings_draft_);
    if (!cfg) return;
    const auto* p = CanProfileRegistry::find(cfg->can.profile_id.data());
    if (!p || !p->frame_count || p->uds || p == CanProfileRegistry::custom()) return;
    const auto action = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    auto& m = cfg->mapping;
    auto& index = ui->mapping_index_;
    index %= p->frame_count;
    if (action == 7 || action == 8) {
        index = (index + (action == 7 ? p->frame_count - 1 : 1)) % p->frame_count;
    } else {
        if (action == 11) m = {};
        else if (action == 9 || action == 10) {
            const auto key = CanIdMapping::key(p->frames[index]);
            for (unsigned i = 0; i < m.count; ++i)
                if (m.rules[i].source == key) { m.rules[i] = m.rules[--m.count]; break; }
            if (action == 10) {
                if (m.count >= CanIdMapping::Capacity) { ui->showSettingsMessage("RULE LIMIT"); return; }
                m.rules[m.count++] = {key, CanIdMapping::Disabled};
            }
        } else if (action >= 1 && action <= 6) {
            constexpr int steps[] = {-256, -16, -1, 1, 16, 256};
            m.offset += steps[action - 1];
        }
        if (!m.valid(p)) { ui->showSettingsMessage("INVALID ID"); return; }
        if (!ui->stageSettings(*cfg, true)) return;
    }
    ui->showSettings(SettingsCategory::CanMapping);
}

void Ui::createUnitSettings(lv_obj_t* panel) {
    const AppConfig& settings = settingsConfig();
    constexpr const char* labels[] = {"TEMPERATURE", "PRESSURE",
                                      "SPEED", "MIXTURE"};
    constexpr const char* options[] = {"Celsius\nFahrenheit", "bar\nkPa\npsi",
                                       "km/h\nmph", "lambda\nAFR"};
    lv_obj_t** dropdowns[] = {&temp_unit_, &pressure_unit_,
                              &speed_unit_, &mixture_unit_};
    const uint16_t selected[] = {
        static_cast<uint16_t>(settings.units.temperature),
        static_cast<uint16_t>(settings.units.pressure),
        static_cast<uint16_t>(settings.units.speed),
        static_cast<uint16_t>(settings.units.mixture)};
    for (int index = 0; index < 4; ++index) {
        const int x = 14 + (index%2) * 384;
        const int y = 12 + (index/2) * 96;
        makeLabel(panel, labels[index], x, y, &lv_font_montserrat_12,
                  UiTheme::muted());
        *dropdowns[index] = lv_dropdown_create(panel);
        EditorWidgets::darkDropdown(*dropdowns[index]);
        lv_obj_set_pos(*dropdowns[index], x, y+22);
        lv_obj_set_size(*dropdowns[index], 356, 54);
        lv_dropdown_set_options(*dropdowns[index], options[index]);
        lv_dropdown_set_selected(*dropdowns[index], selected[index]);
        lv_obj_add_event_cb(*dropdowns[index], settingsEvent,
                            LV_EVENT_VALUE_CHANGED,
                            reinterpret_cast<void*>(UnitsChanged));
    }
    makeSettingsCard(panel,"ODOMETER & TRIP  >",14,260,740,68,settingsCategoryEvent,
                     reinterpret_cast<void*>(static_cast<intptr_t>(SettingsCategory::Odometer)));
    makeLabel(panel, "Unit changes apply to DASH, TRACK and warnings", 170, 210,
              &lv_font_montserrat_14, UiTheme::muted());
}

void Ui::createLayoutSettings(lv_obj_t* panel) {
    const AppConfig& settings = settingsConfig();
    constexpr const char* options = "FULL GRID\nTRACK GRID\nDIAL + ROWS\nGEAR LEFT\nARC STRIP\nROAD SPORT\nLAP TIMER\nENDURANCE\nGAUGES\nTWIN DIALS";
    makeLabel(panel, "DASH", 12, 12, &lv_font_montserrat_12, UiTheme::text());
    makeLabel(panel, "TRACK", 392, 12, &lv_font_montserrat_12, UiTheme::text());
    dash_layout_dropdown_ = lv_dropdown_create(panel);
    track_layout_dropdown_ = lv_dropdown_create(panel);
    const std::array<lv_obj_t*, 2> selectors{dash_layout_dropdown_, track_layout_dropdown_};
    for (std::size_t i = 0; i < selectors.size(); ++i) {
        EditorWidgets::darkDropdown(selectors[i]);
        lv_obj_set_pos(selectors[i], i == 0 ? 72 : 454, 0);
        lv_obj_set_size(selectors[i], 298, 38);
        lv_dropdown_set_options(selectors[i], options);
        lv_dropdown_set_selected(selectors[i], static_cast<uint16_t>(
            i == 0 ? settings.dash_layout : settings.track_layout));
        lv_obj_add_event_cb(selectors[i], settingsEvent, LV_EVENT_VALUE_CHANGED,
            reinterpret_cast<void*>(LayoutPresetChanged));
    }
    auto* dashTab=makeButton(panel, "DASH TILES", 12, 45, 364, 40, layoutSelectEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(PageId::Dash)));
    auto* trackTab=makeButton(panel, "TRACK TILES", 388, 45, 364, 40, layoutSelectEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(PageId::Track)));
    auto* selectedTab=settings_flow_.layout()==PageId::Dash?dashTab:trackTab;
    lv_obj_set_style_text_color(selectedTab,UiTheme::accent(),0);
    lv_obj_set_style_border_color(selectedTab,UiTheme::accent(),0);
    lv_obj_set_style_bg_color(selectedTab,lv_color_mix(UiTheme::accent(),UiTheme::panel(),24),0);
    const auto tiles = activeTiles(settings, settings_flow_.layout());
    const std::size_t count = tiles.size();
    settings_flow_.setLayoutTileCount(count);
    const std::size_t first = settings_flow_.firstSlot();
    for (std::size_t index = 0U;
         index < SettingsFlowModel::kSlotsPerPage && first + index < count;
         ++index) {
        const std::size_t slot = first + index;
        const TileConfig& tile = tiles[slot];
        char text[80];
        std::snprintf(text,sizeof text,"%02u",unsigned(slot+1));
        const int column = static_cast<int>(index % 2U);
        const int row = static_cast<int>(index / 2U);
        lv_obj_t* button = makeSettingsCard(
            panel, text, 12 + column * 376, 92 + row * 58, 364, 50,
            layoutSlotEvent, reinterpret_cast<void*>(slot));
        lv_obj_set_style_pad_all(button,0,0);
        auto* number=lv_obj_get_child(button,0);
        lv_obj_set_width(number,34);
        lv_obj_align(number,LV_ALIGN_LEFT_MID,6,0);
        lv_obj_set_style_text_color(number,UiTheme::accent(),0);
        auto* name=makeLabel(button,parameterDescriptor(tile.parameter).name,48,15,
                             &lv_font_montserrat_14,tile.visible?UiTheme::text():UiTheme::muted());
        lv_obj_set_width(name,228);
        lv_label_set_long_mode(name,LV_LABEL_LONG_DOT);
        makeLabel(button,tile.visible?"VISIBLE":"HIDDEN",288,16,&lv_font_montserrat_12,
                  tile.visible?UiTheme::accent():UiTheme::muted());
        layout_labels_[index]=name;
        layout_slots_[index] = slot;
    }
    lv_obj_t* previous = makeButton(
        panel, "< PREVIOUS", 12, 286, 160, 44, layoutPageEvent,
        reinterpret_cast<void*>(-1));
    if (settings_flow_.pageIndex() == 0U)
        lv_obj_add_state(previous, LV_STATE_DISABLED);
    char page[24];
    std::snprintf(page, sizeof(page), "%u / %u",
                  static_cast<unsigned>(settings_flow_.pageIndex() + 1U),
                  static_cast<unsigned>(settings_flow_.pageCount()));
    makeLabel(panel, page, 360, 298, &lv_font_montserrat_14,
              UiTheme::text());
    lv_obj_t* next = makeButton(
        panel, "NEXT >", 596, 286, 160, 44, layoutPageEvent,
        reinterpret_cast<void*>(1));
    if (settings_flow_.pageIndex() + 1U >= settings_flow_.pageCount())
        lv_obj_add_state(next, LV_STATE_DISABLED);
}

void Ui::createSystemSettings(lv_obj_t* panel) {
    const AppConfig& settings = settingsConfig();
    for(int y:{4,144}) {
        auto* group=EditorWidgets::panel(panel,8,y,752,y==4?130:92);
        lv_obj_set_style_bg_color(group,UiTheme::panel(),0);
        lv_obj_set_style_border_color(group,UiTheme::border(),0);
        lv_obj_set_style_border_width(group,1,0);
        lv_obj_set_style_radius(group,10,0);
    }
    warning_sound_ = lv_checkbox_create(panel);
    EditorWidgets::darkCheckbox(warning_sound_);
    lv_obj_set_pos(warning_sound_, 24, 160);
    lv_checkbox_set_text(warning_sound_, "WARNING SOUND");
    if (settings.warning_sound_enabled)
        lv_obj_add_state(warning_sound_, LV_STATE_CHECKED);
    lv_obj_add_event_cb(warning_sound_, settingsEvent, LV_EVENT_VALUE_CHANGED,
                        reinterpret_cast<void*>(WarningSoundChanged));
    makeLabel(panel,
              currentHardwareProfile().has_do0_buzzer
                  ? "DO0 active buzzer | Startup test always enabled"
                  : "Buzzer unavailable on this board",
              24, 201,
              &lv_font_montserrat_12, UiTheme::muted());
    makeLabel(panel,"DIY DASH   /   800 x 480",24,26,&lv_font_montserrat_20,UiTheme::accent());
    makeLabel(panel,"Firmware build  " __DATE__ "  " __TIME__,24,72,&lv_font_montserrat_14,UiTheme::text());
    makeLabel(panel,"Save a backup in Web Config before a factory reset.",24,106,&lv_font_montserrat_14,UiTheme::muted());
    makeButton(panel, "RESET DASH", 24, 248, 220, 58, settingsResetEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(
                   SettingsResetTarget::DashLayout)));
    makeButton(panel, "RESET TRACK", 274, 248, 220, 58, settingsResetEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(
                   SettingsResetTarget::TrackLayout)));
    auto* factory=makeButton(panel, "FACTORY RESET", 524, 248, 220, 58,
               settingsResetEvent,
               reinterpret_cast<void*>(static_cast<intptr_t>(
                   SettingsResetTarget::Factory)));
    lv_obj_set_style_border_color(factory,UiTheme::red(),0);
    lv_obj_set_style_text_color(factory,UiTheme::red(),0);
#if defined(DIY_DASH_WIFI)
    addConfigButton(panel);
#endif
}

void Ui::update(const CompositeTelemetryView& state,
                const RuntimeDiagnostics& diagnostics,
                const UiRuntimeStatus& status, const AppConfig& config,
                TileWarningEngine& warnings) {
    latest_state_ = state.engineState();
    if (latest_chassis_ && state.chassis()) *latest_chassis_ = *state.chassis();
    if (latest_ecu_ && state.ecu()) *latest_ecu_ = *state.ecu();
    if (monitor_header_ && status.monitor &&
        update_policy_.shouldUpdateSettingsStatus(diagnostics.uptime_ms))
        updateMonitor(state,*status.monitor,diagnostics.uptime_ms);
    latest_racechrono_ = state.raceChronoState();
    latest_ui_status_ = status;
    latest_state_ms_ = diagnostics.uptime_ms;
    for (std::size_t i=0; i<dash_highlights_.size(); ++i) {
        const TileAddress address{PageId::Dash, static_cast<uint8_t>(i)};
        dash_highlights_[i] = warnings.isHighlighted(address);
        dash_data_lost_[i] = warnings.isDataLost(address);
    }
    for (std::size_t i=0; i<track_highlights_.size(); ++i) {
        const TileAddress address{PageId::Track, static_cast<uint8_t>(i)};
        track_highlights_[i] = warnings.isHighlighted(address);
        track_data_lost_[i] = warnings.isDataLost(address);
    }
    if ((update_policy_.shouldUpdateData(PageId::Dash) ||
         update_policy_.shouldUpdateData(PageId::Track)) &&
        update_policy_.allowLayoutUpdates() &&
        update_policy_.takeLayoutDirty()) {
        applyLayout(Page::Dash, config);
        applyLayout(Page::Track, config);
    }
    if (update_policy_.shouldUpdateData(PageId::Dash)) {
        const auto tiles = activeTiles(config, PageId::Dash);
        for (std::size_t i = 0U; i < tiles.size(); ++i)
            dash_tiles_[i].update(tiles[i], config.units, state,
                isRaceChronoParameter(tiles[i].parameter) || isOdometerParameter(tiles[i].parameter) ||
                    capabilities_.supports(tiles[i].parameter),
                dash_highlights_[i], diagnostics.uptime_ms, dash_data_lost_[i]);
    }
    if (update_policy_.shouldUpdateData(PageId::Track)) {
        const auto tiles = activeTiles(config, PageId::Track);
        for (std::size_t i = 0U; i < tiles.size(); ++i)
            track_tiles_[i].update(tiles[i], config.units, state,
                isRaceChronoParameter(tiles[i].parameter) || isOdometerParameter(tiles[i].parameter) ||
                    capabilities_.supports(tiles[i].parameter),
                track_highlights_[i], diagnostics.uptime_ms, track_data_lost_[i]);
    }
    if (diagnostics.uptime_ms - band_refresh_ms_ >= 250U) {
        band_refresh_ms_ = diagnostics.uptime_ms;
        if (update_policy_.shouldUpdateData(PageId::Dash))
            updateStatusBand(PageId::Dash, state, status, config, warnings);
        if (update_policy_.shouldUpdateData(PageId::Track))
            updateStatusBand(PageId::Track, state, status, config, warnings);
    }
    if (settings_status_ &&
        update_policy_.shouldUpdateSettingsStatus(diagnostics.uptime_ms)) {
        char buffer[256];
        buffer[0] = '\0';
        if (settings_flow_.category() == SettingsCategory::DataCan) {
            std::snprintf(buffer, sizeof(buffer),
                "CAN: %s  |  %s\nRX: %u  |  rejected: %u  |  mappings: %u\n"
                "Dropped: %u  |  bus errors: %u%s",
                canStatusText(status.can_status), status.can_mode,
                static_cast<unsigned>(status.received_frames),
                static_cast<unsigned>(status.rejected_frames),
                static_cast<unsigned>(status.decoder_mappings),
                static_cast<unsigned>(status.can_dropped_frames),
                static_cast<unsigned>(status.can_bus_errors),
                status.can_error_passive ? "  |  ERROR PASSIVE" : "");
            if (std::strcmp(status.can_mode, "ECU polling") == 0) {
                const std::size_t used = std::strlen(buffer);
                std::snprintf(buffer + used, sizeof(buffer) - used,
                              "\nECU answers: %u  |  failures: %u",
                              static_cast<unsigned>(status.ecu_answers),
                              static_cast<unsigned>(status.ecu_failures));
            }
        }
        if (buffer[0] != '\0' &&
            std::strcmp(lv_label_get_text(settings_status_), buffer) != 0)
            lv_label_set_text(settings_status_, buffer);
    }
    if (settings_flow_.category() == SettingsCategory::RaceChrono &&
        update_policy_.shouldUpdateSettingsStatus(diagnostics.uptime_ms)) {
        refreshRaceChronoSettings();
    }
    if (settings_flow_.category() == SettingsCategory::Odometer &&
        !auxiliary_screen_ &&
        update_policy_.shouldUpdateSettingsStatus(diagnostics.uptime_ms)) {
        refreshOdometerSettings();
    }
    if (settings_flow_.category() == SettingsCategory::Logging &&
        !auxiliary_screen_ && lv_scr_act() == settings_ &&
        update_policy_.shouldUpdateSettingsStatus(diagnostics.uptime_ms)) {
        refreshLoggingSettings();
    }
    if (logger_ && setNavigationRecording(logger_->status().recording))
        lv_obj_invalidate(lv_scr_act());
    if (commit_toast_ &&
        static_cast<int32_t>(lv_tick_get() - commit_toast_until_ms_) >= 0) {
        lv_obj_add_flag(commit_toast_, LV_OBJ_FLAG_HIDDEN);
    }
    if (update_policy_.allowModalUpdates()) {
        updateWarningModal(warnings);
    }
}

void Ui::updateShiftLight(const VehicleState& state, uint32_t now_ms,
                          const ShiftLightConfig& config) {
    latest_state_ = state;
    latest_state_ms_ = now_ms;
    if (!update_policy_.allowShiftLightUpdates()) return;
    const SignalValue& rpm = state.get(ParameterId::Rpm);
    if (update_policy_.shouldUpdateData(PageId::Dash)) {
        dash_shift_.update(rpm, now_ms, config);
        dash_rpm_.update(rpm, now_ms, config);
    }
    if (update_policy_.shouldUpdateData(PageId::Track)) {
        track_shift_.update(rpm, now_ms, config);
        track_rpm_.update(rpm, now_ms, config);
    }
}
void Ui::navEvent(lv_event_t* event) {
    if (!instance_) return;
    const Page destination = static_cast<Page>(
        reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
    if (instance_->current_page_ == Page::Settings) {
        instance_->requestSettingsExit(destination);
        return;
    }
    instance_->load(destination);
}
void Ui::tileEvent(lv_event_t* event) {
    if (!instance_) return;
    auto* tile = static_cast<TileView*>(lv_event_get_user_data(event));
    if (tile) instance_->openEditor(tile->address());
}
void Ui::prepareDataPage(Page page) {
    if (!config_) return;
    if (update_policy_.takeLayoutDirty()) {
        // Mutate both retained pages while the settings/editor screen is still visible.
        applyLayout(Page::Dash, *config_);
        applyLayout(Page::Track, *config_);
    }
    const PageId id = page == Page::Dash ? PageId::Dash : PageId::Track;
    const auto configs = activeTiles(*config_, id);
    const CompositeTelemetryView state(latest_state_, latest_racechrono_, odometer_,latest_chassis_,latest_ecu_);
    auto refresh = [&](auto& views, const auto& highlights, const auto& lost) {
        for (std::size_t i=0; i<configs.size(); ++i)
            views[i].update(configs[i], config_->units, state,
                isRaceChronoParameter(configs[i].parameter) || isOdometerParameter(configs[i].parameter) ||
                    capabilities_.supports(configs[i].parameter),
                highlights[i], latest_state_ms_, lost[i]);
    };
    if (page == Page::Dash) refresh(dash_tiles_, dash_highlights_, dash_data_lost_);
    else refresh(track_tiles_, track_highlights_, track_data_lost_);
    const auto& rpm = latest_state_.get(ParameterId::Rpm);
    (page == Page::Dash ? dash_rpm_ : track_rpm_).update(rpm, latest_state_ms_, config_->shift);
    (page == Page::Dash ? dash_shift_ : track_shift_).update(rpm, latest_state_ms_, config_->shift);
    lv_obj_update_layout(page == Page::Dash ? dash_ : track_);
}
void Ui::load(Page page) {
    if (page == Page::Settings && current_page_ != Page::Settings) {
        beginSettingsSession();
    }
    if (page != Page::Settings) prepareDataPage(page);
    // Trend buffers live only while their page is on screen.
    if (page != Page::Dash) for (TileView& tile : dash_tiles_) tile.releaseTrend();
    if (page != Page::Track) for (TileView& tile : track_tiles_) tile.releaseTrend();
    current_page_ = page;
    update_policy_.activate(page == Page::Dash ? PageId::Dash :
                            (page == Page::Track ? PageId::Track : PageId::Settings));
    if (page == Page::Dash) lv_scr_load(dash_);
    if (page == Page::Track) lv_scr_load(track_);
    if (page == Page::Settings) showSettings(SettingsCategory::Home);
}

const ConfigCommitRequest* Ui::takeConfigCommit() {
    return commit_model_.takeInPlace();
}

void Ui::configReplaced() {
    if (config_) settings_draft_ = *config_;
    update_policy_.markLayoutDirty();
    if (board_ && config_) board_->setSoftwareBrightness(config_->brightness_percent);
}

void Ui::completeConfigCommit(uint32_t revision, bool success) {
    if (!commit_model_.complete(revision, success)) return;
    if (editor_commit_pending_) {
        editor_commit_pending_ = false;
        if (success) {
            if (editor_return_page_ == Page::Settings)
                settings_draft_ = *config_;
            update_policy_.markLayoutDirty();
            closeEditor();
            showCommitFeedback("SAVED");
        } else {
            if (editor_message_) lv_label_set_text(editor_message_, "SAVE ERROR");
            if (editor_cancel_) {
                auto* caption = lv_obj_get_child(editor_cancel_, 0);
                if (caption) lv_label_set_text(caption, "EXIT WITHOUT SAVE");
                lv_obj_clear_state(editor_cancel_, LV_STATE_DISABLED);
            }
            if (editor_save_) lv_obj_clear_state(editor_save_, LV_STATE_DISABLED);
        }
        lv_obj_invalidate(lv_scr_act());
        return;
    }
    if (reset_commit_pending_) {
        if (commit_model_.busy()) return;
        reset_commit_pending_ = false;
        if (success) {
            settings_draft_ = *config_;
            update_policy_.markLayoutDirty();
            const bool factory =
                reset_commit_target_ == SettingsResetTarget::Factory;
            closeResetConfirmation();
            if (factory) {
                if (board_)
                    board_->setSoftwareBrightness(
                        config_->brightness_percent);
                showSettings(SettingsCategory::Home);
            }
            showCommitFeedback("SAVED");
        } else {
            if (reset_cancel_)
                lv_obj_clear_state(reset_cancel_, LV_STATE_DISABLED);
            if (reset_confirm_)
                lv_obj_clear_state(reset_confirm_, LV_STATE_DISABLED);
            showCommitFeedback("SAVE ERROR");
        }
        lv_obj_invalidate(lv_scr_act());
        return;
    }
    if (pending_settings_exit_) {
        if (commit_model_.busy()) return;
        setSettingsCommitBlocked(false);
        if (success) {
            settings_draft_ = *config_;
            update_policy_.markLayoutDirty();
            finishSettingsExit();
            showCommitFeedback("SAVED");
        } else {
            pending_settings_exit_ = false;
            if (board_ && config_)
                board_->setSoftwareBrightness(config_->brightness_percent);
            showCommitFeedback("SAVE ERROR");
            showSettingsSaveFailure();
        }
        lv_obj_invalidate(lv_scr_act());
        return;
    }
    showCommitFeedback(success ? "SAVED" : "SAVE ERROR");
    lv_obj_invalidate(lv_scr_act());
}

void Ui::showSettingsMessage(const char* message) {
    if (settings_message_) lv_label_set_text(settings_message_, message);
}

void Ui::showCommitFeedback(const char* message) {
    settings_feedback_ = message;
    showSettingsMessage(message);
    if (!commit_toast_) {
        commit_toast_ = lv_label_create(lv_layer_top());
        lv_obj_set_pos(commit_toast_, 640, 10);
        lv_obj_set_width(commit_toast_, 140);
        lv_obj_set_style_text_align(commit_toast_, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_color(commit_toast_, UiTheme::text(), 0);
        lv_obj_set_style_bg_opa(commit_toast_, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(commit_toast_, 6, 0);
        lv_obj_set_style_pad_all(commit_toast_, 8, 0);
        lv_obj_clear_flag(commit_toast_, LV_OBJ_FLAG_CLICKABLE);
    }
    lv_obj_set_style_bg_color(
        commit_toast_, std::strcmp(message, "SAVE ERROR") == 0
                           ? UiTheme::red()
                           : lv_color_hex(0x153B57),
        0);
    lv_label_set_text(commit_toast_, message);
    lv_obj_clear_flag(commit_toast_, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(commit_toast_);
    commit_toast_until_ms_ = lv_tick_get() + 1500U;
}

AppConfig* Ui::draftCandidate(const AppConfig& source) {
    if (!candidate_scratch_)
        candidate_scratch_.reset(new (std::nothrow) AppConfig(source));
    else if (candidate_scratch_.get() != &source)
        *candidate_scratch_ = source;
    return candidate_scratch_.get();
}

bool Ui::stageSettings(AppConfig& candidate, bool reconfigure_runtime) {
    if (!config_ || !candidate.validate().valid) {
        showSettingsMessage("SAVE ERROR");
        if (board_ && config_)
            board_->setSoftwareBrightness(config_->brightness_percent);
        return false;
    }
    if (std::memcmp(&candidate, &settings_draft_, sizeof(candidate)) == 0) {
        return true;
    }
    settings_draft_ = candidate;
    settings_draft_active_ = true;
    commit_model_.markDirty(reconfigure_runtime);
    if (board_) board_->setSoftwareBrightness(
        settings_draft_.brightness_percent);
    settings_feedback_ = "UNSAVED";
    showSettingsMessage(settings_feedback_);
    return true;
}

bool Ui::queueSettingsOnExit() {
    if (const char* error = busError(settings_draft_)) {
        showCommitFeedback(error);
        return false;
    }
    if (!config_ || !commit_model_.queueOnExit(settings_draft_)) return false;
    showCommitFeedback("SAVING");
    return true;
}

const AppConfig& Ui::settingsConfig() const {
    return settings_draft_active_ ? settings_draft_ : *config_;
}

void Ui::beginSettingsSession() {
    if (!config_) return;
    settings_draft_ = *config_;
    settings_draft_active_ = true;
    pending_settings_exit_ = false;
    clearSettingsSaveFailure();
}

void Ui::setSettingsCommitBlocked(bool blocked) {
    if (settings_back_) {
        if (blocked) lv_obj_add_state(settings_back_, LV_STATE_DISABLED);
        else lv_obj_clear_state(settings_back_, LV_STATE_DISABLED);
    }
    if (blocked && !settings_commit_blocker_) {
        settings_commit_blocker_ = lv_obj_create(lv_layer_top());
        lv_obj_set_pos(settings_commit_blocker_, 0, 0);
        lv_obj_set_size(settings_commit_blocker_, 800, 480);
        lv_obj_set_style_bg_opa(settings_commit_blocker_, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_width(settings_commit_blocker_, 0, 0);
        lv_obj_clear_flag(settings_commit_blocker_, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(settings_commit_blocker_, LV_OBJ_FLAG_CLICKABLE);
    } else if (!blocked && settings_commit_blocker_) {
        lv_obj_del(settings_commit_blocker_);
        settings_commit_blocker_ = nullptr;
    }
}

void Ui::requestSettingsExit(Page destination) {
    if (pending_settings_exit_) return;
    if (!commit_model_.dirty()) {
        settings_draft_active_ = false;
        load(destination);
        return;
    }
    if (!queueSettingsOnExit()) return;
    clearSettingsSaveFailure();
    pending_settings_exit_ = true;
    pending_settings_exit_to_page_ = true;
    pending_settings_page_ = destination;
    setSettingsCommitBlocked(true);
}

void Ui::requestSettingsExit(SettingsCategory destination) {
    if (pending_settings_exit_) return;
    if (!commit_model_.dirty()) {
        showSettings(destination);
        return;
    }
    if (!queueSettingsOnExit()) return;
    clearSettingsSaveFailure();
    pending_settings_exit_ = true;
    pending_settings_exit_to_page_ = false;
    pending_settings_category_ = destination;
    setSettingsCommitBlocked(true);
}

void Ui::finishSettingsExit() {
    const bool to_page = pending_settings_exit_to_page_;
    const Page page = pending_settings_page_;
    const SettingsCategory category = pending_settings_category_;
    pending_settings_exit_ = false;
    if (to_page) {
        settings_draft_active_ = false;
        load(page);
    } else {
        settings_flow_.open(category);
        showSettings(category);
    }
}

void Ui::showSettingsSaveFailure() {
    settings_save_failed_ = true;
    if (settings_discard_exit_) return;
    settings_discard_exit_ = makeButton(
        lv_layer_top(), "EXIT WITHOUT SAVE", 500, 404, 280, 58,
        discardSettingsExitEvent);
    lv_obj_set_style_bg_color(settings_discard_exit_, UiTheme::red(), 0);
    lv_obj_set_style_border_color(settings_discard_exit_, UiTheme::text(), 0);
    lv_obj_set_style_border_width(settings_discard_exit_, 2, 0);
    lv_obj_move_foreground(settings_discard_exit_);
}

void Ui::clearSettingsSaveFailure() {
    settings_save_failed_ = false;
    if (!settings_discard_exit_) return;
    lv_obj_del(settings_discard_exit_);
    settings_discard_exit_ = nullptr;
}

void Ui::discardFailedSettingsExit() {
    if (!settings_save_failed_ || !config_ ||
        !commit_model_.discardChanges()) {
        return;
    }
    settings_draft_ = *config_;
    if (board_) board_->setSoftwareBrightness(config_->brightness_percent);
    clearSettingsSaveFailure();
    pending_settings_exit_ = true;
    finishSettingsExit();
}

void Ui::openResetConfirmation(SettingsResetTarget target) {
    if (reset_commit_pending_ || commit_model_.busy()) return;
    closeResetConfirmation();
    settings_flow_.requestReset(target);
    reset_overlay_ = lv_obj_create(lv_layer_top());
    lv_obj_set_size(reset_overlay_, 600, 260);
    lv_obj_center(reset_overlay_);
    lv_obj_set_style_bg_color(reset_overlay_, UiTheme::panel(), 0);
    lv_obj_set_style_border_color(reset_overlay_, UiTheme::red(), 0);
    lv_obj_set_style_border_width(reset_overlay_, 3, 0);
    lv_obj_clear_flag(reset_overlay_, LV_OBJ_FLAG_SCROLLABLE);
    const char* label = target == SettingsResetTarget::DashLayout
                            ? "RESET DASH LAYOUT?"
                        : target == SettingsResetTarget::TrackLayout
                            ? "RESET TRACK LAYOUT?"
                            : "FACTORY RESET ALL SETTINGS?";
    lv_obj_t* title = makeLabel(reset_overlay_, label, 20, 34,
                                &lv_font_montserrat_24, UiTheme::text());
    lv_obj_set_width(title, 560);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    makeLabel(reset_overlay_, "This operation cannot be undone", 164, 98,
              &lv_font_montserrat_14, UiTheme::muted());
    reset_cancel_ = makeButton(reset_overlay_, "CANCEL", 40, 166, 220, 56,
                               settingsConfirmEvent,
                               reinterpret_cast<void*>(0));
    reset_confirm_ = makeButton(reset_overlay_, "CONFIRM", 340, 166, 220, 56,
                                settingsConfirmEvent,
                                reinterpret_cast<void*>(1));
}

void Ui::closeResetConfirmation() {
    if (reset_overlay_) {
        lv_obj_del(reset_overlay_);
        reset_overlay_ = nullptr;
    }
    reset_cancel_ = nullptr;
    reset_confirm_ = nullptr;
    settings_flow_.cancelReset();
}

void Ui::confirmReset() {
    if (!config_ || !settings_flow_.resetPending() ||
        reset_commit_pending_ || commit_model_.busy()) return;
    const SettingsResetTarget target = settings_flow_.pendingReset();
    bool queued = false;
    AppConfig* const scratch =
        target == SettingsResetTarget::Factory ? nullptr
                                               : draftCandidate(settings_draft_);
    if (target == SettingsResetTarget::DashLayout && scratch) {
        AppConfig& candidate = *scratch;
        resetPageLayouts(candidate, PageId::Dash);
        if (candidate.validate().valid) {
            settings_draft_ = candidate;
            commit_model_.markDirty(false);
            queued = commit_model_.queueOnExit(settings_draft_);
        }
    } else if (target == SettingsResetTarget::TrackLayout && scratch) {
        AppConfig& candidate = *scratch;
        resetPageLayouts(candidate, PageId::Track);
        if (candidate.validate().valid) {
            settings_draft_ = candidate;
            commit_model_.markDirty(false);
            queued = commit_model_.queueOnExit(settings_draft_);
        }
    } else if (target == SettingsResetTarget::Factory) {
        queued = commit_model_.queueFactoryReset();
    }
    if (!queued) {
        showSettingsMessage("SAVE ERROR");
        return;
    }
    reset_commit_pending_ = true;
    reset_commit_target_ = target;
    if (reset_cancel_)
        lv_obj_add_state(reset_cancel_, LV_STATE_DISABLED);
    if (reset_confirm_)
        lv_obj_add_state(reset_confirm_, LV_STATE_DISABLED);
    showCommitFeedback("SAVING");
}

void Ui::editorEvent(lv_event_t* event) {
    if (!instance_) return;
    const intptr_t action = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    if (action == 1) instance_->closeEditor();
    if (action == 2) instance_->saveEditor();
}

void Ui::settingsEvent(lv_event_t* event) {
    if (!instance_ || !instance_->config_) return;
    const intptr_t action = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    AppConfig* const scratch =
        instance_->draftCandidate(instance_->settings_draft_);
    if (!scratch) { instance_->showSettingsMessage("SAVE ERROR"); return; }
    AppConfig& candidate = *scratch;

    if (action == LayoutPresetChanged) {
        auto* dropdown = lv_event_get_target(event);
        const auto layout = static_cast<DashboardLayout>(lv_dropdown_get_selected(dropdown));
        if (dropdown == instance_->dash_layout_dropdown_) candidate.dash_layout = layout;
        else candidate.track_layout = layout;
        if (instance_->stageSettings(candidate, false)) {
            instance_->update_policy_.markLayoutDirty();
            instance_->settings_flow_.selectLayout(instance_->settings_flow_.layout());
            instance_->showSettings(SettingsCategory::Layouts);
        }
        return;
    }
    if (action == RpmScaleChanged) {
        candidate.rpm_scale_max = normalizedRpmScale(static_cast<uint16_t>(
            lv_slider_get_value(instance_->rpm_scale_slider_)));
        if (instance_->stageSettings(candidate, false)) {
            instance_->refreshShiftControls();
            instance_->update_policy_.markLayoutDirty();
        }
        return;
    }

    if (action == BrightnessPreview) {
        instance_->update_policy_.setInteractionActive(true);
        const uint8_t value = static_cast<uint8_t>(
            lv_slider_get_value(instance_->brightness_slider_));
        if (instance_->board_) instance_->board_->setSoftwareBrightness(value);
        if (instance_->brightness_value_) {
            char text[12];
            std::snprintf(text, sizeof(text), "%u%%",
                          static_cast<unsigned>(value));
            lv_label_set_text(instance_->brightness_value_, text);
        }
        return;
    }
    if (action == BrightnessCommit) {
        instance_->update_policy_.setInteractionActive(false);
        candidate.brightness_percent = static_cast<uint8_t>(
            lv_slider_get_value(instance_->brightness_slider_));
        instance_->stageSettings(candidate, false);
        return;
    }
    if (action == TrendWindowChanged) {
        constexpr uint16_t windows[] = {5U, 10U, 15U, 20U};
        const uint16_t index = lv_dropdown_get_selected(instance_->trend_window_dropdown_);
        candidate.trend_window_s = windows[index < 4U ? index : 2U];
        if (instance_->stageSettings(candidate, false))
            instance_->update_policy_.markLayoutDirty();
        return;
    }
    if (action == SourceChanged) {
        candidate.data_source = lv_dropdown_get_selected(
            instance_->source_dropdown_) == 1U ? DataSource::Can
                                                : DataSource::Demo;
        instance_->stageSettings(candidate, true);
        return;
    }
    if (action == BitrateChanged) {
        constexpr uint32_t bitrates[] = {125000U, 250000U, 500000U, 1000000U};
        candidate.can.bitrate = bitrates[lv_dropdown_get_selected(
            instance_->bitrate_dropdown_)];
        instance_->stageSettings(candidate, true);
        return;
    }
    if (action == CanAckChanged) {
        candidate.can_ack =
            lv_obj_has_state(lv_event_get_target(event), LV_STATE_CHECKED);
        instance_->stageSettings(candidate, true);
        return;
    }
    if (action == TimeoutDecrease || action == TimeoutIncrease) {
        if (action == TimeoutDecrease)
            lv_spinbox_decrement(instance_->can_timeout_);
        else
            lv_spinbox_increment(instance_->can_timeout_);
        candidate.can.timeout_ms = static_cast<uint32_t>(
            lv_spinbox_get_value(instance_->can_timeout_));
        instance_->stageSettings(candidate, true);
        return;
    }

    ShiftField field = ShiftField::Start;
    lv_obj_t* slider = nullptr;
    if (action == ShiftStartChanged) {
        field = ShiftField::Start; slider = instance_->shift_start_;
    } else if (action == ShiftRedChanged) {
        field = ShiftField::Red; slider = instance_->shift_red_;
    } else if (action == ShiftFlashChanged) {
        field = ShiftField::Flash; slider = instance_->shift_flash_;
    } else if (action == ShiftMaxChanged) {
        field = ShiftField::Maximum; slider = instance_->shift_max_;
    }
    if (slider) {
        candidate.shift = SettingsFlowModel::correctedShift(
            candidate.shift, field,
            static_cast<uint16_t>(lv_slider_get_value(slider)));
        instance_->stageSettings(candidate, false);
        instance_->refreshShiftControls();
        return;
    }
    if (action == ShiftFlashEnabledChanged) {
        candidate.shift.flash_enabled = lv_obj_has_state(
            instance_->shift_flash_enabled_, LV_STATE_CHECKED);
        instance_->stageSettings(candidate, false);
        return;
    }
    if (action == WarningSoundChanged) {
        candidate.warning_sound_enabled = lv_obj_has_state(
            instance_->warning_sound_, LV_STATE_CHECKED);
        instance_->stageSettings(candidate, false);
        return;
    }

    if (action == UnitsChanged) {
        candidate.units.temperature = static_cast<TemperatureUnit>(
            lv_dropdown_get_selected(instance_->temp_unit_));
        candidate.units.pressure = static_cast<PressureUnit>(
            lv_dropdown_get_selected(instance_->pressure_unit_));
        candidate.units.speed = static_cast<SpeedUnit>(
            lv_dropdown_get_selected(instance_->speed_unit_));
        candidate.units.mixture = static_cast<MixtureUnit>(
            lv_dropdown_get_selected(instance_->mixture_unit_));
        instance_->stageSettings(candidate, false);
    }
}

void Ui::settingsCategoryEvent(lv_event_t* event) {
    if (!instance_) return;
    instance_->showSettings(static_cast<SettingsCategory>(
        reinterpret_cast<intptr_t>(lv_event_get_user_data(event))));
}

void Ui::settingsResetEvent(lv_event_t* event) {
    if (!instance_) return;
    instance_->openResetConfirmation(static_cast<SettingsResetTarget>(
        reinterpret_cast<intptr_t>(lv_event_get_user_data(event))));
}

void Ui::settingsConfirmEvent(lv_event_t* event) {
    if (!instance_) return;
    const intptr_t confirm = reinterpret_cast<intptr_t>(
        lv_event_get_user_data(event));
    if (confirm != 0) instance_->confirmReset();
    else instance_->closeResetConfirmation();
}

void Ui::settingsBackEvent(lv_event_t*) {
    if (!instance_) return;
    if (instance_->pending_settings_exit_) return;
    instance_->requestSettingsExit(SettingsCategory::Home);
}

void Ui::discardSettingsExitEvent(lv_event_t*) {
    if (instance_) instance_->discardFailedSettingsExit();
}

void Ui::layoutPageEvent(lv_event_t* event) {
    if (!instance_) return;
    const intptr_t direction = reinterpret_cast<intptr_t>(
        lv_event_get_user_data(event));
    const bool changed = direction < 0 ? instance_->settings_flow_.previousPage()
                                       : instance_->settings_flow_.nextPage();
    if (changed) instance_->showSettings(SettingsCategory::Layouts);
}

void Ui::layoutSelectEvent(lv_event_t* event) {
    if (!instance_) return;
    instance_->settings_flow_.selectLayout(static_cast<PageId>(
        reinterpret_cast<intptr_t>(lv_event_get_user_data(event))));
    instance_->showSettings(SettingsCategory::Layouts);
}

void Ui::layoutSlotEvent(lv_event_t* event) {
    if (!instance_) return;
    const std::size_t index = static_cast<std::size_t>(
        reinterpret_cast<intptr_t>(lv_event_get_user_data(event)));
    instance_->openEditor({instance_->settings_flow_.layout(),
                           static_cast<uint8_t>(index)});
}

void Ui::spinDecreaseEvent(lv_event_t* event) {
    auto* spinbox = static_cast<lv_obj_t*>(lv_event_get_user_data(event));
    if (spinbox) lv_spinbox_decrement(spinbox);
}

void Ui::spinIncreaseEvent(lv_event_t* event) {
    auto* spinbox = static_cast<lv_obj_t*>(lv_event_get_user_data(event));
    if (spinbox) lv_spinbox_increment(spinbox);
}

void Ui::updateWarningModal(TileWarningEngine& warnings) {
    warning_engine_ = &warnings;
    const auto modal = warnings.nextModal();
    if (!modal.has_value()) {
        if (warning_panel_) { lv_obj_del(warning_panel_); warning_panel_ = nullptr; }
        return;
    }
    warning_address_ = modal->address;
    if (!warning_panel_) {
        warning_panel_ = lv_obj_create(lv_layer_top()); lv_obj_set_size(warning_panel_, 620, 300);
        lv_obj_center(warning_panel_); lv_obj_set_style_bg_color(warning_panel_, lv_color_hex(0x5A0909), 0);
        lv_obj_set_style_border_color(warning_panel_, UiTheme::red(), 0);
        lv_obj_set_style_border_width(warning_panel_, 5, 0);
        lv_obj_clear_flag(warning_panel_, LV_OBJ_FLAG_SCROLLABLE);
        warning_text_ = makeLabel(warning_panel_, "", 20, 20, &lv_font_montserrat_24, UiTheme::text());
        lv_obj_set_width(warning_text_, 570); lv_obj_set_style_text_align(warning_text_, LV_TEXT_ALIGN_CENTER, 0);
        makeButton(warning_panel_, "ACKNOWLEDGE", 180, 220, 260, 52, warningEvent);
    }
    const PresentedValue current = UnitPresenter::present(modal->parameter, modal->current_native, config_->units);
    const PresentedValue threshold = UnitPresenter::present(modal->parameter, modal->threshold_native, config_->units);
    char more[32] = "";
    if (modal->remaining_count)
        std::snprintf(more, sizeof(more), "\nMore warnings: %u",
                      static_cast<unsigned>(modal->remaining_count));
    char text[256];
    std::snprintf(text, sizeof(text), "WARNING%s\n%s\n%s%.1f %s\nLimit: %.1f %s%s",
        modal->data_lost ? " - DATA LOST" : "",
        parameterDescriptor(modal->parameter).name,
        modal->data_lost ? "Last: " : "",
        static_cast<double>(current.value), current.unit,
        static_cast<double>(threshold.value), threshold.unit, more);
    // Avoid re-laying out the label every frame when nothing changed.
    if (std::strcmp(lv_label_get_text(warning_text_), text) != 0)
        lv_label_set_text(warning_text_, text);
    lv_obj_move_foreground(warning_panel_);
}

void Ui::warningEvent(lv_event_t*) {
    if (!instance_ || !instance_->warning_engine_) return;
    instance_->warning_engine_->acknowledge(instance_->warning_address_);
    if (instance_->warning_panel_) {
        lv_obj_del(instance_->warning_panel_); instance_->warning_panel_ = nullptr;
    }
}

// Priority: unacknowledged warning > acknowledged warning > lost data >
// warm-up > RaceChrono state (TRACK) > all normal.
void Ui::updateStatusBand(PageId page, const CompositeTelemetryView& state,
                          const UiRuntimeStatus& status, const AppConfig& config,
                          TileWarningEngine& warnings) {
    StatusBandView& band = page == PageId::Dash ? dash_band_ : track_band_;
    if (!band.visible()) return;
    char title[96];
    char detail[128];
    const auto modal = warnings.nextModal();
    if (modal.has_value()) {
        const PresentedValue value = UnitPresenter::present(modal->parameter, modal->current_native, config.units);
        const PresentedValue limit = UnitPresenter::present(modal->parameter, modal->threshold_native, config.units);
        std::snprintf(title, sizeof(title), "%s %.1f %s  LIMIT %.1f",
                      parameterDescriptor(modal->parameter).short_name,
                      static_cast<double>(value.value), value.unit,
                      static_cast<double>(limit.value));
        std::snprintf(detail, sizeof(detail), "%s%s",
                      modal->data_lost ? "DATA LOST - last value shown | " : "",
                      modal->remaining_count ? "More warnings pending - acknowledge on screen"
                                             : "Active - acknowledge on screen");
        band.show(StatusTone::Alert, title, detail);
        return;
    }
    const auto tiles = activeTiles(config, page);
    for (std::size_t i = 0U; i < tiles.size(); ++i) {
        const TileAddress address{page, static_cast<uint8_t>(i)};
        if (!warnings.isHighlighted(address)) continue;
        std::snprintf(title, sizeof(title), "%s WARNING ACTIVE",
                      parameterDescriptor(tiles[i].parameter).short_name);
        std::snprintf(detail, sizeof(detail), "%s",
                      warnings.isDataLost(address)
                          ? "Acknowledged | sensor data lost, last value kept"
                          : "Acknowledged | clears after the reset value is reached");
        band.show(StatusTone::Caution, title, detail);
        return;
    }
    for (std::size_t i = 0U; i < tiles.size(); ++i) {
        const TileConfig& tile = tiles[i];
        if (!tile.visible || !tile.temperature_bar.enabled ||
            parameterDescriptor(tile.parameter).native_unit != NativeUnit::Celsius) continue;
        const SignalValue& signal = state.get(tile.parameter,tile.can_source);
        if (!signal.valid || signal.value >= tile.temperature_bar.ready_native) continue;
        const PresentedValue ready = UnitPresenter::present(tile.parameter, tile.temperature_bar.ready_native, config.units);
        std::snprintf(title, sizeof(title), "ENGINE WARMING UP");
        std::snprintf(detail, sizeof(detail), "Keep revs moderate until %s reaches %.0f %s",
                      parameterDescriptor(tile.parameter).short_name,
                      static_cast<double>(ready.value), ready.unit);
        band.show(StatusTone::Caution, title, detail);
        return;
    }
    if (page == PageId::Track) {
        const char* state_text = "OFF";
        StatusTone tone = StatusTone::Info;
        switch (status.racechrono_connection) {
            case RaceChronoConnectionState::Disabled: state_text = "DISABLED"; break;
            case RaceChronoConnectionState::Advertising: state_text = "WAITING FOR PHONE"; break;
            case RaceChronoConnectionState::Connected: state_text = "CONNECTED"; break;
            case RaceChronoConnectionState::Configuring: state_text = "CONFIGURING"; break;
            case RaceChronoConnectionState::Active: state_text = "ACTIVE"; tone = StatusTone::Normal; break;
            case RaceChronoConnectionState::NoData: state_text = "NO DATA"; tone = StatusTone::Caution; break;
            case RaceChronoConnectionState::Error: state_text = "ERROR"; tone = StatusTone::Alert; break;
        }
        std::snprintf(title, sizeof(title), "RACECHRONO %s", state_text);
        std::snprintf(detail, sizeof(detail), "GPS %s | %u satellites | %u channels active",
                      status.racechrono.gps_fix_type >= 3U ? "3D FIX"
                      : status.racechrono.gps_fix_type == 2U ? "2D FIX" : "NO FIX",
                      static_cast<unsigned>(status.racechrono.satellites),
                      static_cast<unsigned>(status.racechrono.active_channels));
        band.show(tone, title, detail);
        return;
    }
    band.show(StatusTone::Normal, "ALL SYSTEMS NORMAL", "No active warnings");
}

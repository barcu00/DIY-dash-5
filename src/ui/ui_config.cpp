#if defined(DIY_DASH_WIFI)
#include "ui.h"

#include <cstdio>

#include "ui/editor_widgets.h"

using namespace EditorWidgets;

namespace {
enum ConfigAction : intptr_t {
    kConfigEnter = 1,
    kConfigExit,
};

lv_obj_t* row(lv_obj_t* screen, int y, const char* caption, const char* value) {
    label(screen, caption, 120, y + 8, &lv_font_montserrat_16, UiTheme::muted());
    return label(screen, value, 330, y, &lv_font_montserrat_28);
}
}  // namespace

void Ui::addConfigButton(lv_obj_t* panel) {
    button(panel, "WI-FI CONFIG", 520, 160, 224, 58, configEvent, kConfigEnter, true);
}

void Ui::configEvent(lv_event_t* event) {
    if (!instance_) return;
    const intptr_t action = reinterpret_cast<intptr_t>(lv_event_get_user_data(event));
    if (action == kConfigEnter) instance_->config_request_ = true;
    if (action == kConfigExit) instance_->config_exit_ = true;
}

bool Ui::takeConfigModeRequest() {
    const bool requested = config_request_;
    config_request_ = false;
    return requested;
}

bool Ui::takeConfigModeExit() {
    const bool requested = config_exit_;
    config_exit_ = false;
    return requested;
}

void Ui::showConfigScreen(const char* ssid, const char* password, const char* address) {
    if (config_screen_) return;
    config_screen_ = lv_obj_create(nullptr);
    styleScreen(config_screen_);
    lv_obj_t* title = label(config_screen_, "CONFIG", 0, 28, &lv_font_montserrat_48, UiTheme::accent());
    lv_obj_set_width(title, 800);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    char text[64];
    row(config_screen_, 120, "WI-FI NETWORK", ssid);
    row(config_screen_, 172, "PASSWORD", password);
    std::snprintf(text, sizeof(text), "http://%s", address);
    row(config_screen_, 224, "OPEN IN BROWSER", text);
    config_clients_ = row(config_screen_, 276, "CONNECTED", "0");
    config_clients_shown_ = 0U;
    lv_obj_t* hint = label(config_screen_,
        "The dash is paused: RaceChrono BLE and data logging are stopped.",
        0, 340, &lv_font_montserrat_14, UiTheme::muted());
    lv_obj_set_width(hint, 800);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, 0);
    button(config_screen_, "EXIT CONFIG", 280, 392, 240, 64, configEvent, kConfigExit, true);
    lv_scr_load(config_screen_);
}

void Ui::updateConfigScreen(unsigned clients) {
    if (!config_screen_ || !config_clients_ || clients == config_clients_shown_) return;
    config_clients_shown_ = clients;
    char text[12];
    std::snprintf(text, sizeof(text), "%u", clients);
    lv_label_set_text(config_clients_, text);
}

void Ui::showConfigFailed() {
    showSettingsMessage("WI-FI START FAILED");
}

void Ui::closeConfigScreen() {
    if (!config_screen_) return;
    lv_obj_t* screen = config_screen_;
    config_screen_ = nullptr;
    config_clients_ = nullptr;
    showSettings(SettingsCategory::System);
    lv_obj_del_async(screen);
}
#endif  // DIY_DASH_WIFI

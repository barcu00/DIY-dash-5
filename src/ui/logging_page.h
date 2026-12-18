#pragma once

#include <array>
#include <cstddef>
#include <lvgl.h>

#include "logging/log_parameters.h"
#include "telemetry/parameter_id.h"

// Widgets of SETTINGS > LOGGING. Created in PSRAM when the page opens and
// destroyed with it, so the page costs Ui a single pointer.
struct LoggingPage {
    bool edit_second = false;
    lv_obj_t* panel = nullptr;
    // Main view.
    lv_obj_t* card_state = nullptr;
    lv_obj_t* card_detail = nullptr;
    lv_obj_t* record_button = nullptr;
    lv_obj_t* record_label = nullptr;
    lv_obj_t* record_state = nullptr;
    lv_obj_t* auto_switch = nullptr;
    lv_obj_t* trigger_dropdown = nullptr;
    lv_obj_t* comparator_dropdown = nullptr;
    lv_obj_t* threshold_field = nullptr;
    lv_obj_t* stop_dropdown = nullptr;
    lv_obj_t* parameters_summary = nullptr;
    std::array<ParameterId, parameterCount() + 1U> trigger_options{};
    std::size_t trigger_count = 0U;
    // Parameter list view.
    bool list_view = false;
    // false: values available now (profile, RaceChrono, odometer);
    // true: every parameter, for a selection made ahead of a profile change.
    bool show_all = false;
    LogParameterList available{};
    std::size_t list_page = 0U;
    std::array<lv_obj_t*, 14> list_boxes{};
    std::array<ParameterId, 14> list_parameters{};
    lv_obj_t* list_page_label = nullptr;
    // 0: none, 1: main view, 2: parameter list. Rendered after the event,
    // never inside the handler of a widget that the render deletes.
    uint8_t pending_render = 0U;
};

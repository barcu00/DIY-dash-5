#pragma once

#include <array>
#include <cstddef>
#include <lvgl.h>

#include "ecu/custom_profile.h"

// SETTINGS > DATA & CAN > CUSTOM PROFILE. Created in PSRAM when the page
// opens (with an editable copy of the profile) and destroyed with it.
struct CustomProfilePage {
    lv_obj_t* panel = nullptr;
    CustomCanProfile draft{};
    bool dirty = false;
    bool signal_view = false;
    std::size_t list_page = 0U;
    std::size_t signal = 0U;
    // 0: none, 1: list, 2: signal. Rendered after the event that asked.
    uint8_t pending_render = 0U;
    lv_obj_t* copy_dropdown = nullptr;
    lv_obj_t* summary = nullptr;
    // Signal view widgets.
    lv_obj_t* parameter = nullptr;
    lv_obj_t* kind = nullptr;
    lv_obj_t* timeout = nullptr;
    lv_obj_t* extended = nullptr;
    lv_obj_t* dlc = nullptr;
    lv_obj_t* byte = nullptr;
    lv_obj_t* type = nullptr;
    lv_obj_t* order = nullptr;
    lv_obj_t* bit = nullptr;
    lv_obj_t* inverted = nullptr;
    // Hex keypad (CAN ID).
    lv_obj_t* hex_text = nullptr;
    std::array<char, 12> hex{};
};

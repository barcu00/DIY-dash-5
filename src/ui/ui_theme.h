#pragma once
#include <lvgl.h>
#include "settings/display_theme.h"
namespace UiTheme {
inline DisplayTheme current{};
inline lv_color_t accent() { return lv_color_hex(DisplayTheme::inks[current.accent]); }
inline lv_color_t background() { return lv_color_hex(DisplayTheme::surfaces[current.background]); }
inline lv_color_t panel() { return lv_color_hex(DisplayTheme::surfaces[current.panel]); }
inline lv_color_t border() { return lv_color_hex(DisplayTheme::inks[current.border]); }
inline lv_color_t text() { return lv_color_hex(0xF8FBFF); }
inline lv_color_t muted() { return lv_color_hex(0xA7BED4); }
inline lv_color_t blue() { return lv_color_hex(0x00D5F4); }
inline lv_color_t green() { return lv_color_hex(0x00EB58); }
inline lv_color_t yellow() { return lv_color_hex(0xEEEF00); }
inline lv_color_t orange() { return lv_color_hex(0xFF9200); }
inline lv_color_t red() { return lv_color_hex(0xFF2020); }
}  // namespace UiTheme

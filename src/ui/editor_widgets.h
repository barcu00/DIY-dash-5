#pragma once
#include <lvgl.h>
#include "ui/ui_theme.h"
namespace EditorWidgets {
inline lv_obj_t* label(lv_obj_t* parent,const char* text,int x,int y,
    const lv_font_t* font=&lv_font_montserrat_14,lv_color_t color=UiTheme::text()) {
    auto* o=lv_label_create(parent);lv_label_set_text(o,text);lv_obj_set_pos(o,x,y);
    lv_obj_set_style_text_font(o,font,0);lv_obj_set_style_text_color(o,color,0);return o;
}
inline void switchStyle(lv_obj_t* o) {
    lv_obj_set_style_bg_color(o,UiTheme::border(),LV_PART_MAIN);
    lv_obj_set_style_bg_color(o,UiTheme::accent(),LV_PART_INDICATOR|LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(o,UiTheme::text(),LV_PART_KNOB);
    lv_obj_set_style_shadow_width(o,0,LV_PART_KNOB);
}
// The same surface is used for cards, inputs, actions and selected tabs.
inline void frame(lv_obj_t* o) {
    lv_obj_set_style_bg_color(o,UiTheme::panel(),0);
    lv_obj_set_style_bg_opa(o,LV_OPA_COVER,0);
    lv_obj_set_style_border_color(o,UiTheme::border(),0);
    lv_obj_set_style_border_width(o,1,0);
    lv_obj_set_style_shadow_width(o,0,0);
    lv_obj_set_style_radius(o,10,0);
    lv_obj_set_style_text_color(o,UiTheme::text(),0);
}
inline void control(lv_obj_t* o) {
    frame(o);
    // The default LVGL theme otherwise fades disabled buttons towards white.
    lv_obj_set_style_color_filter_opa(o,LV_OPA_TRANSP,LV_STATE_DISABLED);
    lv_obj_set_style_color_filter_opa(o,LV_OPA_TRANSP,LV_STATE_PRESSED);
    lv_obj_set_style_text_opa(o,LV_OPA_50,LV_STATE_DISABLED);
    lv_obj_set_style_border_opa(o,LV_OPA_COVER,LV_STATE_DISABLED);
    lv_obj_set_style_bg_color(o,lv_color_mix(UiTheme::accent(),UiTheme::panel(),40),LV_STATE_PRESSED);
}
inline void drawSelection(lv_event_t* e) {
    auto* o=lv_event_get_target(e);
    if(!lv_obj_has_state(o,LV_STATE_USER_1) || lv_obj_has_state(o,LV_STATE_DISABLED)) return;
    lv_area_t a;
    lv_obj_get_coords(o,&a);
    const int mid=(a.x1+a.x2)/2;
    const int half=lv_area_get_width(&a)>120?24:10;
    lv_area_set(&a,mid-half,a.y2-5,mid+half,a.y2-4);
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_color=UiTheme::accent();
    lv_draw_rect(lv_event_get_draw_ctx(e),&d,&a);
}
inline void selectButton(lv_obj_t* o,bool selected) {
    if(selected==lv_obj_has_state(o,LV_STATE_USER_1)) return;
    if(selected) lv_obj_add_state(o,LV_STATE_USER_1);
    else lv_obj_clear_state(o,LV_STATE_USER_1);
    lv_obj_invalidate(o);
}
inline void buttonStyle(lv_obj_t* o,bool selected=false) {
    control(o);
    lv_obj_set_style_text_color(o,UiTheme::accent(),LV_STATE_USER_1);
    lv_obj_add_event_cb(o,drawSelection,LV_EVENT_DRAW_MAIN,nullptr);
    selectButton(o,selected);
}
inline lv_obj_t* button(lv_obj_t* parent,const char* text,int x,int y,int w,int h,
    lv_event_cb_t cb,intptr_t action=0,bool accent=false) {
    auto* o=lv_btn_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    buttonStyle(o,accent);
    if(cb)lv_obj_add_event_cb(o,cb,LV_EVENT_CLICKED,reinterpret_cast<void*>(action));
    auto* t=lv_label_create(o);
    lv_label_set_text(t,text);
    lv_obj_set_style_text_font(t,&lv_font_montserrat_14,0);
    lv_obj_center(t);
    return o;
}
inline lv_obj_t* panel(lv_obj_t* parent,int x,int y,int w,int h) {
    auto* o=lv_obj_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,h);
    lv_obj_set_style_pad_all(o,0,0);lv_obj_set_style_bg_color(o,UiTheme::background(),0);
    lv_obj_set_style_border_width(o,0,0);lv_obj_set_style_radius(o,0,0);lv_obj_clear_flag(o,LV_OBJ_FLAG_SCROLLABLE);return o;
}
inline void dropdownPopup(lv_event_t* e) {
    auto* list=lv_dropdown_get_list(lv_event_get_target(e));if(!list)return;
    frame(list);
    lv_obj_set_style_bg_color(list,UiTheme::panel(),LV_PART_SELECTED);
    lv_obj_set_style_text_color(list,UiTheme::accent(),LV_PART_SELECTED);
}
inline void darkDropdown(lv_obj_t* o) {
    control(o);
    lv_obj_add_event_cb(o,dropdownPopup,LV_EVENT_CLICKED,nullptr);
}
inline void darkCheckbox(lv_obj_t* o) {
    lv_obj_set_style_text_color(o,UiTheme::text(),0);lv_obj_set_style_text_font(o,&lv_font_montserrat_14,0);
    lv_obj_set_style_bg_color(o,UiTheme::panel(),LV_PART_INDICATOR);
    lv_obj_set_style_border_color(o,UiTheme::border(),LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(o,UiTheme::accent(),LV_PART_INDICATOR|LV_STATE_CHECKED);
}
inline lv_obj_t* field(lv_obj_t* parent,int x,int y,int w,int32_t min,int32_t max,
    int32_t value,uint8_t digits=6,uint8_t separator=5) {
    auto* o=lv_spinbox_create(parent);lv_obj_set_pos(o,x,y);lv_obj_set_size(o,w,52);
    lv_spinbox_set_range(o,min,max);lv_spinbox_set_digit_format(o,digits,separator);
    lv_spinbox_set_value(o,value);lv_obj_set_style_text_font(o,&lv_font_montserrat_24,0);
    lv_obj_set_style_text_color(o,UiTheme::text(),0);lv_obj_set_style_text_align(o,LV_TEXT_ALIGN_CENTER,0);
    control(o);
    return o;
}
}

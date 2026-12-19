#pragma once
#include <lvgl.h>

void createNavigationView(lv_obj_t* parent,int active,lv_event_cb_t callback);
// Shows a red REC mark in the navigation bar while a data log records.
// Returns true when the state changed (the caller redraws the screen).
bool setNavigationRecording(bool recording);
void refreshNavigationTheme(lv_obj_t* parent);

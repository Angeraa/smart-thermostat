#pragma once

#include "lvgl/lvgl.h"

lv_obj_t* createButton(lv_obj_t* parent, const char* text, int32_t width, int32_t height, const lv_font_t* font, lv_event_cb_t event_cb, void* user_data = nullptr, lv_obj_t** outLabel = nullptr);
lv_obj_t* createTopbar(lv_obj_t* parent, const char* title, lv_obj_t* leftButton, lv_obj_t* rightButton);
lv_obj_t* createOption(lv_obj_t* parent, const char* title, const char* value, lv_obj_t** outLabel);

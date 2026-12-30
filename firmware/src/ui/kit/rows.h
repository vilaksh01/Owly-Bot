// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Lists, and the rows of Settings and pages like it.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

#include "ui/kit/icons.h"

lv_obj_t* makeList(lv_obj_t* screen, int top = 30, int height = 210);
lv_obj_t* card(lv_obj_t* list, int height);
void section(lv_obj_t* list, const char* title);
void toggleRow(lv_obj_t* list, const char* title, bool* value, void (*changed)());
void sliderRow(lv_obj_t* list, const char* title, uint8_t* value, int max, void (*changed)(bool done));
void segmentRow(lv_obj_t* list, const char* title, uint8_t* value, const char* const* map, void (*changed)());
void infoRow(lv_obj_t* list, const char* key, const String& value);
lv_obj_t* navRow(lv_obj_t* list, Icon icon, uint32_t colour, const String& title, const String& value,
                 lv_event_cb_t clicked, intptr_t data = 0);

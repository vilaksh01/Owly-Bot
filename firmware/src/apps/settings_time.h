// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The Date and time pages of Settings. "Set automatically" takes the time from an iPhone, the
// computer bridge, the web page or Wi-Fi (which needs the time zone); off, it is typed here.
#pragma once
#include <lvgl.h>

#include <Arduino.h>

String timeSettingsSummary();           // for the Settings list
void timeSettings(lv_obj_t* list);      // time format, automatic or not, time zone
void timeByHand(lv_obj_t* list, void (*done)());

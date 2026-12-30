// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Shapes, for what is drawn by hand.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

lv_color_t hex(uint32_t c);

void shape(lv_layer_t* layer, float x, float y, float w, float h, uint32_t colour,
           int radius = LV_RADIUS_CIRCLE);  // centred on (x, y)
void stroke(lv_layer_t* layer, float x1, float y1, float x2, float y2, int width, uint32_t colour);
void triangle(lv_layer_t* layer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t colour);
void drawBattery(lv_layer_t* layer, float x, float y, float w, float h, int level, bool plugged,
                 uint32_t behind);

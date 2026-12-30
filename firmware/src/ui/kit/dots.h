// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Dot-matrix type, for the things you read from across a desk.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

void dotText(lv_layer_t* layer, const String& text, float x, float y, float pitch, uint32_t colour,
             bool solid = false);
float dotWidth(const String& text, float pitch);
uint8_t dotColumn(char c, int column);  // of the 5 x 7 glyph, bit 0 at the top
lv_obj_t* dotLabel(lv_obj_t* parent, const String& text, int x, int y, float pitch, uint32_t colour);
void dotSet(lv_obj_t* dotLabel, const String& text);  // same length or shorter

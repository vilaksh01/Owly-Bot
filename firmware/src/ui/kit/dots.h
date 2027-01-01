// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Dot-matrix type, for the things you read from across a desk.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

// Each dot drawn alone is a job for the renderer, and a headline has a hundred. So they are stamped into one mask when
// they change, and that is drawn in a single pass.
struct DotMask {
  lv_image_dsc_t image = {};
  uint8_t* pixels = nullptr;
  ~DotMask();
  bool clear(int w, int h);  // false if there is no memory for it
  void drop();
  void dot(float x, float y, float size);
  void draw(lv_layer_t* layer, int x, int y, uint32_t colour) const;
};

void dotText(lv_layer_t* layer, const String& text, float x, float y, float pitch, uint32_t colour,
             bool solid = false);
float dotWidth(const String& text, float pitch);
uint8_t dotColumn(char c, int column);  // of the 5 x 7 glyph, bit 0 at the top
lv_obj_t* dotLabel(lv_obj_t* parent, const String& text, int x, int y, float pitch, uint32_t colour);
void dotSet(lv_obj_t* dotLabel, const String& text);  // same length or shorter

// A field of dots, lit from the bottom of each column: a graph, or with one row a gauge.
lv_obj_t* dotField(lv_obj_t* parent, int x, int y, int columns, int rows, float pitch);
void dotFill(lv_obj_t* dotField, const uint8_t* heights, uint32_t lit, uint32_t unlit);  // a height for each column

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/kit/draw.h"

#include <algorithm>

#include "core/look/theme.h"
#include "hal/saving.h"

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }

// The screen is drawn in strips, and a drawing is asked for again for each strip it touches. The library prepares every
// piece each time, also those that are nowhere near the strip, so they are left out here.
static bool elsewhere(const lv_layer_t* layer, float left, float top, float right, float bottom) {
  const lv_area_t& strip = layer->_clip_area;
  return right < strip.x1 || left > strip.x2 || bottom < strip.y1 || top > strip.y2;
}

void shape(lv_layer_t* layer, float x, float y, float w, float h, uint32_t colour, int radius) {
  if (elsewhere(layer, x - w / 2 - 2, y - h / 2 - 2, x + w / 2 + 2, y + h / 2 + 2)) return;
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = hex(colour);
  d.radius = radius;
  lv_area_t a;
  a.x1 = lroundf(x - w / 2);
  a.y1 = lroundf(y - h / 2);
  a.x2 = a.x1 + max(1L, lroundf(w)) - 1;
  a.y2 = a.y1 + max(1L, lroundf(h)) - 1;
  lv_draw_rect(layer, &d, &a);
}

void stroke(lv_layer_t* layer, float x1, float y1, float x2, float y2, int width, uint32_t colour) {
  int room = width + 2;
  if (elsewhere(layer, min(x1, x2) - room, min(y1, y2) - room, max(x1, x2) + room, max(y1, y2) + room)) return;
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = hex(colour);
  d.width = width;
  d.round_start = d.round_end = 1;
  d.p1.x = x1;
  d.p1.y = y1;
  d.p2.x = x2;
  d.p2.y = y2;
  lv_draw_line(layer, &d);
}

void triangle(lv_layer_t* layer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t colour) {
  if (elsewhere(layer, min({x1, x2, x3}) - 2, min({y1, y2, y3}) - 2, max({x1, x2, x3}) + 2, max({y1, y2, y3}) + 2)) return;
  lv_draw_triangle_dsc_t d;
  lv_draw_triangle_dsc_init(&d);
  d.color = hex(colour);
  d.p[0].x = x1;
  d.p[0].y = y1;
  d.p[1].x = x2;
  d.p[1].y = y2;
  d.p[2].x = x3;
  d.p[2].y = y3;
  lv_draw_triangle(layer, &d);
}

static void bolt(lv_layer_t* layer, float x, float y, float k, uint32_t colour, uint32_t halo) {
  static const int8_t around[][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {0, 0}};
  for (auto& o : around) {
    float ox = x + o[0], oy = y + o[1];
    uint32_t c = o[0] || o[1] ? halo : colour;
    triangle(layer, ox + 3 * k, oy - 9 * k, ox - 6 * k, oy + 2 * k, ox + 1 * k, oy + 2 * k, c);
    triangle(layer, ox - 1 * k, oy - 2 * k, ox + 6 * k, oy - 2 * k, ox - 3 * k, oy + 9 * k, c);
  }
}

// Outline, level and, while the cable is in, a green bolt.
void drawBattery(lv_layer_t* layer, float x, float y, float w, float h, int level, bool plugged,
                 uint32_t behind) {
  bool big = h > 30;
  float edge = big ? 3 : 1, gap = big ? 5 : 2;
  uint32_t rim = plugged ? GO_GREEN : pal->dim;
  uint32_t fill = plugged ? (darkTheme() ? 0x17692A : 0x9BE3AC)
                  : level <= 20 ? pal->accent : saving() ? pal->warn : pal->text;
  float r = big ? 14 : 4;
  shape(layer, x + w / 2, y + h / 2, w, h, rim, r);
  shape(layer, x + w / 2, y + h / 2, w - 2 * edge, h - 2 * edge, behind, r - edge);
  float inner = (w - 2 * gap) * max(level, 6) / 100.0f;
  shape(layer, x + gap + inner / 2, y + h / 2, inner, h - 2 * gap, fill, r - gap);
  shape(layer, x + w + (big ? 5 : 2), y + h / 2, big ? 6 : 2, h * 0.4f, rim, big ? 3 : 1);
  if (plugged) bolt(layer, x + w / 2, y + h / 2, big ? 2.6f : 0.85f, GO_GREEN, behind);
}

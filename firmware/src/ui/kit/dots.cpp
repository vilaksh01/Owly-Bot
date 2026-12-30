// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/kit/dots.h"

#include "ui/kit/draw.h"
#include "ui/ui_kit.h"

// Classic 5x7 capitals and figures: five columns per glyph, bit 0 at the top.
static const uint8_t* glyph(char c) {
  static const uint8_t letters[26][5] = {
      {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
      {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
      {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
      {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
      {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
      {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
      {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
      {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
      {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}};
  static const uint8_t figures[10][5] = {
      {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46},
      {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
      {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
      {0x06, 0x49, 0x49, 0x29, 0x1E}};
  static const uint8_t colon[5] = {0x00, 0x36, 0x36, 0x00, 0x00}, percent[5] = {0x23, 0x13, 0x08, 0x64, 0x62},
                       dash[5] = {0x08, 0x08, 0x08, 0x08, 0x08}, blank[5] = {};
  c = toupper(c);
  if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
  if (c >= '0' && c <= '9') return figures[c - '0'];
  return c == ':' ? colon : c == '%' ? percent : c == '-' ? dash : blank;
}

uint8_t dotColumn(char c, int column) { return column >= 0 && column < 5 ? glyph(c)[column] : 0; }

float dotWidth(const String& text, float pitch) { return text.length() ? (text.length() * 6 - 1) * pitch : 0; }

void dotText(lv_layer_t* layer, const String& text, float x, float y, float pitch, uint32_t colour, bool solid) {
  float dot = solid ? pitch + 1 : max(2.0f, pitch * 0.82f);
  for (size_t i = 0; i < text.length(); i++) {
    const uint8_t* g = glyph(text[i]);
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++)
        if (g[cx] >> cy & 1)
          shape(layer, x + (i * 6 + cx) * pitch + pitch / 2, y + cy * pitch + pitch / 2, dot, dot, colour,
                solid ? 0 : LV_RADIUS_CIRCLE);
  }
}

// A headline is a hundred round dots, and each one drawn alone is a job for the renderer. So the
// words are stamped into one mask when they change, and that is drawn in a single pass.
struct DotLabel {
  String text;
  float pitch;
  uint32_t colour;
  lv_image_dsc_t mask = {};
  uint8_t* pixels = nullptr;
  size_t room = 0;
  ~DotLabel() {
    lv_image_cache_drop(&mask);
    free(pixels);
  }
};

// One dot, smoothed at its edge, into a mask of w x h.
static void stampDot(uint8_t* mask, int w, int h, float x, float y, float radius) {
  for (int py = max(0, (int)(y - radius - 1)); py <= min(h - 1, (int)(y + radius + 1)); py++)
    for (int px = max(0, (int)(x - radius - 1)); px <= min(w - 1, (int)(x + radius + 1)); px++) {
      float inside = radius + 0.5f - hypotf(px + 0.5f - x, py + 0.5f - y);
      uint8_t cover = inside >= 1 ? 255 : inside <= 0 ? 0 : (uint8_t)(inside * 255);
      if (cover > mask[py * w + px]) mask[py * w + px] = cover;
    }
}

static void describe(lv_image_dsc_t& mask, const uint8_t* pixels, int w, int h) {
  lv_image_cache_drop(&mask);
  mask.header.magic = LV_IMAGE_HEADER_MAGIC;
  mask.header.cf = LV_COLOR_FORMAT_A8;
  mask.header.w = w;
  mask.header.h = h;
  mask.header.stride = w;
  mask.data_size = w * h;
  mask.data = pixels;
}

static void drawMask(lv_layer_t* layer, const lv_image_dsc_t& mask, const lv_area_t& a, uint32_t colour) {
  lv_draw_image_dsc_t picture;
  lv_draw_image_dsc_init(&picture);
  picture.src = &mask;
  picture.recolor = hex(colour);
  picture.recolor_opa = LV_OPA_COVER;
  lv_area_t at = {a.x1, a.y1, a.x1 + (int32_t)mask.header.w - 1, a.y1 + (int32_t)mask.header.h - 1};
  lv_draw_image(layer, &picture, &at);
}

static bool stampDots(DotLabel* d) {
  int w = ceilf(dotWidth(d->text, d->pitch)) + 2, h = ceilf(7 * d->pitch) + 2;
  if (w <= 2) return false;
  if ((size_t)(w * h) > d->room) {
    free(d->pixels);
    d->pixels = (uint8_t*)ps_malloc(w * h);
    d->room = d->pixels ? w * h : 0;
  }
  if (!d->pixels) return false;
  memset(d->pixels, 0, w * h);
  float radius = max(2.0f, d->pitch * 0.82f) / 2;
  for (size_t i = 0; i < d->text.length(); i++)
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++) {
        if (!(dotColumn(d->text[i], cx) >> cy & 1)) continue;
        stampDot(d->pixels, w, h, (i * 6 + cx + 0.5f) * d->pitch, (cy + 0.5f) * d->pitch, radius);
      }
  describe(d->mask, d->pixels, w, h);
  return true;
}

static void onDotEvent(lv_event_t* e) {
  DotLabel* d = (DotLabel*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    delete d;
    return;
  }
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  if (!d->pixels && !stampDots(d)) return;
  drawMask(lv_event_get_layer(e), d->mask, a, d->colour);
}

lv_obj_t* dotLabel(lv_obj_t* parent, const String& text, int x, int y, float pitch, uint32_t colour) {
  lv_obj_t* o = box(parent, x, y, ceilf(dotWidth(text, pitch)) + 2, ceilf(7 * pitch) + 2, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  DotLabel* d = new DotLabel;
  d->text = text;
  d->pitch = pitch;
  d->colour = colour;
  lv_obj_add_event_cb(o, onDotEvent, LV_EVENT_DRAW_MAIN_END, d);
  lv_obj_add_event_cb(o, onDotEvent, LV_EVENT_DELETE, d);
  lv_obj_set_user_data(o, d);
  return o;
}

void dotSet(lv_obj_t* o, const String& text) {
  DotLabel* d = (DotLabel*)lv_obj_get_user_data(o);
  if (d->text == text) return;
  d->text = text;
  free(d->pixels);  // stamped again when it is next drawn
  d->pixels = nullptr;
  d->room = 0;
  lv_obj_invalidate(o);
}

// The dots that are lit and those that are not are a mask each, for the same reason.
struct DotField {
  int columns, rows, w, h;
  float pitch;
  uint32_t lit = 0, unlit = 0;
  uint8_t* pixels = nullptr;  // both, one after the other
  uint8_t* heights = nullptr;
  lv_image_dsc_t on = {}, off = {};
  ~DotField() {
    lv_image_cache_drop(&on), lv_image_cache_drop(&off);
    free(pixels), free(heights);
  }
};

static void onFieldEvent(lv_event_t* e) {
  DotField* f = (DotField*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    delete f;
    return;
  }
  if (!f->on.data) return;
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  drawMask(lv_event_get_layer(e), f->off, a, f->unlit);
  drawMask(lv_event_get_layer(e), f->on, a, f->lit);
}

lv_obj_t* dotField(lv_obj_t* parent, int x, int y, int columns, int rows, float pitch) {
  DotField* f = new DotField;
  f->columns = columns, f->rows = rows, f->pitch = pitch;
  f->w = ceilf(columns * pitch), f->h = ceilf(rows * pitch);
  f->pixels = (uint8_t*)ps_malloc(f->w * f->h * 2);
  f->heights = (uint8_t*)malloc(columns);
  lv_obj_t* o = box(parent, x, y, f->w, f->h, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  lv_obj_add_event_cb(o, onFieldEvent, LV_EVENT_DRAW_MAIN_END, f);
  lv_obj_add_event_cb(o, onFieldEvent, LV_EVENT_DELETE, f);
  lv_obj_set_user_data(o, f);
  return o;
}

void dotFill(lv_obj_t* o, const uint8_t* heights, uint32_t lit, uint32_t unlit) {
  DotField* f = (DotField*)lv_obj_get_user_data(o);
  if (!f->pixels || !f->heights) return;
  bool same = f->on.data && f->lit == lit && f->unlit == unlit && !memcmp(f->heights, heights, f->columns);
  if (same) return;
  memcpy(f->heights, heights, f->columns);
  f->lit = lit, f->unlit = unlit;
  memset(f->pixels, 0, f->w * f->h * 2);
  uint8_t *on = f->pixels, *off = f->pixels + f->w * f->h;
  float radius = max(2.0f, f->pitch * 0.82f) / 2;
  for (int x = 0; x < f->columns; x++)
    for (int y = 0; y < f->rows; y++)
      stampDot(f->rows - y <= heights[x] ? on : off, f->w, f->h, (x + 0.5f) * f->pitch, (y + 0.5f) * f->pitch, radius);
  describe(f->on, on, f->w, f->h);
  describe(f->off, off, f->w, f->h);
  lv_obj_invalidate(o);
}

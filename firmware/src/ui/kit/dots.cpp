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

static float dotSize(float pitch) { return max(2.0f, pitch * 0.82f); }

void dotText(lv_layer_t* layer, const String& text, float x, float y, float pitch, uint32_t colour, bool solid) {
  float dot = solid ? pitch + 1 : dotSize(pitch);
  for (size_t i = 0; i < text.length(); i++) {
    const uint8_t* g = glyph(text[i]);
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++)
        if (g[cx] >> cy & 1)
          shape(layer, x + (i * 6 + cx) * pitch + pitch / 2, y + cy * pitch + pitch / 2, dot, dot, colour,
                solid ? 0 : LV_RADIUS_CIRCLE);
  }
}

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
  mask.header.magic = LV_IMAGE_HEADER_MAGIC;
  mask.header.cf = LV_COLOR_FORMAT_A8;
  mask.header.w = w;
  mask.header.h = h;
  mask.header.stride = w;
  mask.data_size = w * h;
  mask.data = pixels;
}

DotMask::~DotMask() { drop(); }

void DotMask::drop() {
  lv_image_cache_drop(&image);
  free(pixels);
  pixels = nullptr;
}

bool DotMask::clear(int w, int h) {
  drop();
  pixels = (uint8_t*)ps_calloc(w, h);
  if (pixels) describe(image, pixels, w, h);
  return pixels;
}

void DotMask::dot(float x, float y, float size) { stampDot(pixels, image.header.w, image.header.h, x, y, size / 2); }

void DotMask::draw(lv_layer_t* layer, int x, int y, uint32_t colour) const {
  if (!pixels) return;
  lv_draw_image_dsc_t picture;
  lv_draw_image_dsc_init(&picture);
  picture.src = &image;
  picture.recolor = hex(colour);
  picture.recolor_opa = LV_OPA_COVER;
  lv_area_t at = {x, y, x + (int32_t)image.header.w - 1, y + (int32_t)image.header.h - 1};
  lv_draw_image(layer, &picture, &at);
}

struct DotLabel {
  String text;
  float pitch;
  uint32_t colour;
  DotMask mask;
};

static void stampDots(DotLabel* d) {
  int w = ceilf(dotWidth(d->text, d->pitch)) + 2, h = ceilf(7 * d->pitch) + 2;
  if (w <= 2 || !d->mask.clear(w, h)) return;
  for (size_t i = 0; i < d->text.length(); i++)
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++)
        if (dotColumn(d->text[i], cx) >> cy & 1)
          d->mask.dot((i * 6 + cx + 0.5f) * d->pitch, (cy + 0.5f) * d->pitch, dotSize(d->pitch));
}

static void onDotEvent(lv_event_t* e) {
  DotLabel* d = (DotLabel*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    delete d;
    return;
  }
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  if (!d->mask.pixels) stampDots(d);
  d->mask.draw(lv_event_get_layer(e), a.x1, a.y1, d->colour);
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
  d->mask.drop();  // stamped again when it is next drawn
  lv_obj_invalidate(o);
}

// The dots that are lit and those that are not are a mask each, for the same reason.
struct DotField {
  int columns, rows, w, h;
  float pitch;
  uint32_t lit = 0, unlit = 0;
  DotMask on, off;
  uint8_t* heights = nullptr;
  ~DotField() { free(heights); }
};

static void onFieldEvent(lv_event_t* e) {
  DotField* f = (DotField*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    delete f;
    return;
  }
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  f->off.draw(lv_event_get_layer(e), a.x1, a.y1, f->unlit);
  f->on.draw(lv_event_get_layer(e), a.x1, a.y1, f->lit);
}

lv_obj_t* dotField(lv_obj_t* parent, int x, int y, int columns, int rows, float pitch) {
  DotField* f = new DotField;
  f->columns = columns, f->rows = rows, f->pitch = pitch;
  f->w = ceilf(columns * pitch), f->h = ceilf(rows * pitch);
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
  if (!f->heights) return;
  bool same = f->on.pixels && f->lit == lit && f->unlit == unlit && !memcmp(f->heights, heights, f->columns);
  if (same) return;
  memcpy(f->heights, heights, f->columns);
  f->lit = lit, f->unlit = unlit;
  if (!f->on.clear(f->w, f->h) || !f->off.clear(f->w, f->h)) return;
  for (int x = 0; x < f->columns; x++)
    for (int y = 0; y < f->rows; y++)
      (f->rows - y <= heights[x] ? f->on : f->off).dot((x + 0.5f) * f->pitch, (y + 0.5f) * f->pitch, dotSize(f->pitch));
  lv_obj_invalidate(o);
}

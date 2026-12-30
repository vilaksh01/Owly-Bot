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
  // One dot, smoothed at its edge, copied wherever the letters have one.
  float size = max(2.0f, d->pitch * 0.82f), radius = size / 2;
  for (size_t i = 0; i < d->text.length(); i++)
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++) {
        if (!(dotColumn(d->text[i], cx) >> cy & 1)) continue;
        float x = (i * 6 + cx) * d->pitch + d->pitch / 2, y = cy * d->pitch + d->pitch / 2;
        for (int py = max(0, (int)(y - radius - 1)); py <= min(h - 1, (int)(y + radius + 1)); py++)
          for (int px = max(0, (int)(x - radius - 1)); px <= min(w - 1, (int)(x + radius + 1)); px++) {
            float inside = radius + 0.5f - hypotf(px + 0.5f - x, py + 0.5f - y);
            uint8_t cover = inside >= 1 ? 255 : inside <= 0 ? 0 : (uint8_t)(inside * 255);
            if (cover > d->pixels[py * w + px]) d->pixels[py * w + px] = cover;
          }
      }
  lv_image_cache_drop(&d->mask);
  d->mask.header.magic = LV_IMAGE_HEADER_MAGIC;
  d->mask.header.cf = LV_COLOR_FORMAT_A8;
  d->mask.header.w = w;
  d->mask.header.h = h;
  d->mask.header.stride = w;
  d->mask.data_size = w * h;
  d->mask.data = d->pixels;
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
  lv_draw_image_dsc_t picture;
  lv_draw_image_dsc_init(&picture);
  picture.src = &d->mask;
  picture.recolor = hex(d->colour);
  picture.recolor_opa = LV_OPA_COVER;
  lv_area_t at = {a.x1, a.y1, a.x1 + (int32_t)d->mask.header.w - 1, a.y1 + (int32_t)d->mask.header.h - 1};
  lv_draw_image(lv_event_get_layer(e), &picture, &at);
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

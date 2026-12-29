// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The side lights as a torch: any colour, from a glimmer to bright. The screen stays as it is. It stays lit on other
// pages and with the screen asleep, until it is switched off here or in the control panel.
#include "apps/apps.h"
#include "core/settings.h"
#include "hal/fx.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

static const int W = 304, H = 92, TOP = 34, ROUND = 16;  // the spectrum: every hue across, down to white
static uint16_t* pixels = nullptr;
static lv_image_dsc_t picture;
static lv_obj_t *marker, *slider, *percent, *key;
static const uint32_t WHITES[] = {0xFFB46B, 0xFFE4CE, 0xDCE6FF};  // a candle, a lamp, the day

static uint32_t chosen() { return (uint32_t)cfg.torch[0] << 16 | (uint32_t)cfg.torch[1] << 8 | cfg.torch[2]; }

static uint32_t colourAt(int x, int y) {  // a hue at the top, turning into white on the way down
  int h = x * 1536 / W, f = h & 255, i = h >> 8, up = 255 - y * 255 / (H - 1);
  int r = i == 0 || i == 5 ? 255 : i == 1 ? 255 - f : i == 4 ? f : 0;
  int g = i == 1 || i == 2 ? 255 : i == 3 ? 255 - f : i == 0 ? f : 0;
  int b = i == 3 || i == 4 ? 255 : i == 5 ? 255 - f : i == 2 ? f : 0;
  auto part = [&](int v) { return (uint32_t)(255 - up * (255 - v) / 255); };
  return part(r) << 16 | part(g) << 8 | part(b);
}

static bool paint() {  // once: it is the same in every theme
  if (pixels) return true;
  pixels = (uint16_t*)ps_malloc(W * H * 3);
  if (!pixels) return false;
  uint8_t* alpha = (uint8_t*)(pixels + W * H);
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      uint32_t c = colourAt(x, y);
      pixels[y * W + x] = (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F);
      float dx = ROUND - 0.5f - min(x, W - 1 - x), dy = ROUND - 0.5f - min(y, H - 1 - y);
      bool corner = dx > 0 && dy > 0;
      alpha[y * W + x] = corner ? 255 * constrain(ROUND - sqrtf(dx * dx + dy * dy) + 0.5f, 0.0f, 1.0f) : 255;
    }
  picture.header.magic = LV_IMAGE_HEADER_MAGIC;
  picture.header.cf = LV_COLOR_FORMAT_RGB565A8;
  picture.header.w = W, picture.header.h = H, picture.header.stride = W * 2;
  picture.data_size = W * H * 3;
  picture.data = (const uint8_t*)pixels;
  return true;
}

static void show() {  // the slider and the key follow the light
  bool on = fxTorchOn();
  lv_obj_set_style_bg_color(slider, hex(on ? chosen() : pal->dim), LV_PART_INDICATOR);
  lv_label_set_text_fmt(percent, "%d%%", cfg.torchLevel);
  lv_obj_set_style_bg_color(key, hex(on ? SIGNAL : pal->raised), 0);
  lv_obj_t* caption = lv_obj_get_child(key, 0);
  lv_label_set_text(caption, T(on ? "On" : "Off").c_str());
  lv_obj_set_style_text_color(caption, hex(on ? PAPER : pal->text), 0);
}

static void choose(uint32_t rgb) {
  cfg.torch[0] = rgb >> 16, cfg.torch[1] = rgb >> 8, cfg.torch[2] = rgb;
  fxTorch(true);
  show();
}

static void onSpectrum(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) return settingsSave();
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  int x = constrain(p.x - MARGIN, 0, W - 1), y = constrain(p.y - TOP, 0, H - 1);
  lv_obj_set_pos(marker, constrain(x - 13, 0, W - 26), constrain(y - 13, 0, H - 26));
  lv_obj_set_style_bg_color(marker, hex(colourAt(x, y)), 0);
  lv_obj_set_hidden(marker, false);
  choose(colourAt(x, y));
}

static void onLevel(lv_event_t* e) {
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) return settingsSave();
  cfg.torchLevel = lv_slider_get_value(slider);
  fxTorch(true);
  show();
}

static void onSwitch(lv_event_t*) {
  fxTorch(!fxTorchOn());
  show();
}

static void onWhite(lv_event_t* e) {
  lv_obj_set_hidden(marker, true);  // these are not in the spectrum
  choose(WHITES[(intptr_t)lv_event_get_user_data(e)]);
  settingsSave();
}

static void build(lv_obj_t* scr) {
  lv_obj_t* field = box(scr, MARGIN, TOP, W, H, pal->card, ROUND);
  lv_obj_set_gesture_bubble(field, false);  // dragging is not a swipe back
  lv_obj_set_clickable(field, true);
  if (paint()) {
    lv_obj_set_style_bg_opa(field, LV_OPA_TRANSP, 0);
    lv_image_set_src(lv_image_create(field), &picture);
  }
  for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED}) lv_obj_add_event_cb(field, onSpectrum, code, nullptr);
  marker = box(field, 0, 0, 26, 26, chosen(), 13);
  lv_obj_set_style_border_width(marker, 3, 0);
  lv_obj_set_style_border_color(marker, hex(PAPER), 0);
  lv_obj_set_clickable(marker, false);
  int best = INT32_MAX;  // where the colour is: the nearest one on a coarse grid
  bool white = false;
  for (uint32_t w : WHITES) white |= w == chosen();
  int bestX = 0, bestY = 0;
  for (int y = 0; y < H; y += 4)
    for (int x = 0; x < W; x += 4) {
      uint32_t c = colourAt(x, y);
      int r = (int)(c >> 16) - cfg.torch[0], g = (int)(c >> 8 & 255) - cfg.torch[1], b = (int)(c & 255) - cfg.torch[2];
      int d = r * r + g * g + b * b;
      if (d < best) best = d, bestX = x, bestY = y;
    }
  lv_obj_set_pos(marker, constrain(bestX - 13, 0, W - 26), constrain(bestY - 13, 0, H - 26));
  lv_obj_set_hidden(marker, white);

  slider = lv_slider_create(scr);
  lv_obj_set_pos(slider, MARGIN, 134);
  lv_obj_set_size(slider, 240, KEY_H);
  lv_slider_set_range(slider, 1, 100);
  lv_slider_set_value(slider, cfg.torchLevel, LV_ANIM_OFF);
  lv_obj_set_gesture_bubble(slider, false);
  lv_obj_set_style_radius(slider, 14, LV_PART_MAIN);
  lv_obj_set_style_radius(slider, 14, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(slider, hex(pal->card), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(slider, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_bg_opa(slider, LV_OPA_TRANSP, LV_PART_KNOB);
  for (lv_event_code_t code : {LV_EVENT_VALUE_CHANGED, LV_EVENT_RELEASED}) lv_obj_add_event_cb(slider, onLevel, code, nullptr);
  percent = label(scr, "", &owlyFont16, pal->text, 256, 146, 56);
  lv_obj_set_style_text_align(percent, LV_TEXT_ALIGN_CENTER, 0);

  key = button(scr, "Off", MARGIN, BOTTOM - KEY_H, 148, KEY_H, pal->raised, pal->text);
  pressable(key, onSwitch);
  for (int i = 0; i < 3; i++) pressable(box(scr, 164 + i * 52, BOTTOM - KEY_H, KEY_H, KEY_H, WHITES[i], LV_RADIUS_CIRCLE), onWhite, i);
  show();
}

static void enter() {
  if (!fxTorchOn()) fxTorch(true);  // you opened it to have light
}

const App torchApp = {"Torch", build, nullptr, nullptr, nullptr, enter, false};

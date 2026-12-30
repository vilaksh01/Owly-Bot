// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/app_art.h"

#include "core/look/app_tone.h"
#include "core/look/colour.h"

namespace {

struct Look {
  AppTone::Kind kind;
  int16_t hue;
};

Look lookOf(Icon icon) {
  switch (icon) {
    case Icon::Inbox: return {AppTone::Vivid, 258};
    case Icon::Agents: return {AppTone::Vivid, 300};
    case Icon::Remote: return {AppTone::Vivid, 5};
    case Icon::Mic: return {AppTone::Slate, 270};
    case Icon::Folder: return {AppTone::Vivid, 250};
    case Icon::Play: return {AppTone::Vivid, 280};
    case Icon::Owl: return {AppTone::Vivid, 185};
    case Icon::Settings: return {AppTone::Stone, 270};
    case Icon::Apps: return {AppTone::Slate, 270};
    case Icon::Calc: return {AppTone::Vivid, 38};
    case Icon::Timer: return {AppTone::Vivid, 22};
    case Icon::Code: return {AppTone::Slate, 270};
    case Icon::Wifi: return {AppTone::Vivid, 215};
    case Icon::Clock: return {AppTone::Slate, 270};
    case Icon::Check: return {AppTone::Vivid, 145};
    case Icon::Pencil: return {AppTone::Sunny, 92};
    case Icon::Wallet: return {AppTone::Vivid, 168};
    case Icon::Partly: return {AppTone::Vivid, 235};
    case Icon::Qr: return {AppTone::Vivid, 340};
    // the ones only card apps ask for
    case Icon::Dice: return {AppTone::Vivid, 25};
    case Icon::Ball: return {AppTone::Vivid, 40};
    case Icon::Palette: return {AppTone::Vivid, 215};
    case Icon::Heart: return {AppTone::Vivid, 8};
    case Icon::Star: return {AppTone::Vivid, 285};
    case Icon::Sun: return {AppTone::Vivid, 230};
    case Icon::Moon: return {AppTone::Vivid, 275};
    case Icon::Computer: return {AppTone::Vivid, 200};
    case Icon::Torch: return {AppTone::Vivid, 262};
    case Icon::Bell: return {AppTone::Vivid, 25};
    case Icon::Speaker: return {AppTone::Vivid, 325};
    default: return {AppTone::Vivid, 250};
  }
}

struct Paint {
  uint32_t yellow = oklchToRgb(0.86f, 0.17f, 90), amber = oklchToRgb(0.75f, 0.16f, 70), red = oklchToRgb(0.62f, 0.23f, 25),
           green = oklchToRgb(0.80f, 0.20f, 148), blue = oklchToRgb(0.68f, 0.16f, 250), ink = oklchToRgb(0.24f, 0.02f, 270);
};

// Drawn, as drawIcon is, on a grid of 48 around the middle.
void drawApp(lv_layer_t* l, Icon icon, float cx, float cy, float k, const AppTone& c) {
  static const Paint paint;
  static const uint32_t slate = appTone(AppTone::Slate, 270).disc;
  auto box_ = [&](float x, float y, float w, float h, float r, uint32_t colour) {
    shape(l, cx + x * k, cy + y * k, w * k, h * k, colour, r >= 99 ? LV_RADIUS_CIRCLE : lroundf(r * k));
  };
  auto line = [&](float x1, float y1, float x2, float y2, float w, uint32_t colour) {
    stroke(l, cx + x1 * k, cy + y1 * k, cx + x2 * k, cy + y2 * k, max(1L, lroundf(w * k)), colour);
  };
  auto tri = [&](float x1, float y1, float x2, float y2, float x3, float y3, uint32_t colour) {
    triangle(l, cx + x1 * k, cy + y1 * k, cx + x2 * k, cy + y2 * k, cx + x3 * k, cy + y3 * k, colour);
  };
  auto spark = [&](float x, float y, float r, uint32_t colour) {
    float w = r * 0.34f;  // each point runs on to the middle, so no seam shows
    tri(x, y - r, x - w, y, x + w, y, colour);
    tri(x, y + r, x - w, y, x + w, y, colour);
    tri(x - r, y, x, y - w, x, y + w, colour);
    tri(x + r, y, x, y - w, x, y + w, colour);
    box_(x, y, w * 1.5f, w * 1.5f, w * 0.3f, colour);
  };
  switch (icon) {
    case Icon::Inbox:  // an envelope, its flap paler
      box_(0, 0, 29, 21, 4, c.ink);
      tri(-12.5f, -8.5f, 12.5f, -8.5f, 0, 3.5f, c.tint);
      line(-12.5f, -8, 0, 3.5f, 2, c.disc);
      line(12.5f, -8, 0, 3.5f, 2, c.disc);
      break;
    case Icon::Agents:
      spark(-2, 1.5f, 15, c.ink);
      spark(11, -10, 6, paint.yellow);
      break;
    case Icon::Remote:  // two joined notes
      line(-6, -9, -6, 8, 2.8f, c.ink);
      line(9, -12, 9, 5, 2.8f, c.ink);
      for (int i = 0; i < 3; i++) line(-6, -9 + i * 1.8f, 9, -12 + i * 1.8f, 2.8f, c.ink);
      box_(-9, 8.5f, 9.5f, 8, 99, c.ink);
      box_(6, 5.5f, 9.5f, 8, 99, c.ink);
      break;
    case Icon::Mic:
      box_(0, -5, 12, 20, 99, paint.red);
      line(-10, -2, -8.5f, 4, 2.6f, c.ink);
      line(10, -2, 8.5f, 4, 2.6f, c.ink);
      line(-8.5f, 4, 0, 9, 2.6f, c.ink);
      line(8.5f, 4, 0, 9, 2.6f, c.ink);
      line(0, 9, 0, 14, 2.6f, c.ink);
      line(-6, 14, 6, 14, 2.6f, c.ink);
      break;
    case Icon::Folder:  // a sheet looking out of it
      box_(-6, -8, 14, 8, 2.5f, paint.amber);
      box_(0, -1, 28, 18, 4, paint.amber);
      box_(1, -4, 21, 12, 2, c.ink);
      box_(0, 4, 28, 15, 4, paint.yellow);
      break;
    case Icon::Play:  // a game pad
      box_(0, 0, 32, 18, 9, c.ink);
      box_(-10, 5, 11, 12, 5, c.ink);
      box_(10, 5, 11, 12, 5, c.ink);
      box_(-8, -0.5f, 9.5f, 3.2f, 1, c.shade);
      box_(-8, -0.5f, 3.2f, 9.5f, 1, c.shade);
      box_(6, 1.5f, 4.4f, 4.4f, 99, paint.red);
      box_(11, -2.5f, 4.4f, 4.4f, 99, paint.amber);
      break;
    case Icon::Owl:
      tri(-13, -5, -12, -16, -3, -10, c.ink);
      tri(13, -5, 12, -16, 3, -10, c.ink);
      box_(0, 1, 27, 27, 12, c.ink);
      for (int side = -1; side <= 1; side += 2) {
        box_(side * 6, -2, 10.5f, 10.5f, 99, paint.ink);
        box_(side * 6, -2, 5.6f, 5.6f, 99, paint.yellow);
        box_(side * 6, -2, 2.4f, 2.4f, 99, paint.ink);
      }
      tri(-2.8f, 4, 2.8f, 4, 0, 9, paint.amber);
      break;
    case Icon::Settings:
      for (int i = 0; i < 8; i++) {
        float a = i * PI / 4;
        line(cosf(a) * 8, sinf(a) * 8, cosf(a) * 13.5f, sinf(a) * 13.5f, 5.6f, c.ink);
      }
      box_(0, 0, 21, 21, 99, c.ink);
      box_(0, 0, 9, 9, 99, c.shade);
      break;
    case Icon::Apps: {
      const uint32_t four[] = {paint.blue, paint.yellow, paint.green, paint.red};
      for (int i = 0; i < 4; i++) box_(i % 2 ? 7 : -7, i / 2 ? 7 : -7, 11, 11, 3.5f, four[i]);
      break;
    }
    case Icon::Calc:
      box_(0, 0, 23, 30, 5, c.ink);
      box_(0, -8.5f, 16, 7, 2, c.shade);
      for (int i = 0; i < 9; i++)
        box_(-6 + i % 3 * 6, -0.5f + i / 3 * 5.2f, 3.9f, 3.9f, 99, i == 8 ? paint.red : c.disc);
      break;
    case Icon::Timer:  // a stopwatch
      box_(0, -14, 9, 4, 1.5f, c.ink);
      line(10, -9, 12, -11, 3.4f, c.ink);
      box_(0, 2, 28, 28, 99, c.ink);
      box_(0, 2, 20, 20, 99, c.tint);
      line(0, 2, 0, -4.5f, 3, c.shade);
      line(0, 2, 4.5f, 5, 3, c.shade);
      break;
    case Icon::Code:  // a prompt
      line(-11, -7, -3, 0, 4, c.disc == slate ? paint.green : c.ink);
      line(-3, 0, -11, 7, 4, c.disc == slate ? paint.green : c.ink);
      line(2, 8, 12, 8, 4, c.ink);
      break;
    case Icon::Clock: {
      box_(0, 0, 32, 32, 99, c.ink);
      for (int i = 0; i < 12; i++) {
        float a = i * PI / 6, r = i % 3 ? 1.4f : 2.4f;
        box_(sinf(a) * 13, -cosf(a) * 13, r, r, 99, paint.ink);
      }
      line(0, 0, -5, -4, 3, paint.ink);
      line(0, 0, 5.5f, -8, 2.4f, paint.ink);
      line(0, 0, 1, 10.5f, 1.4f, paint.red);
      box_(0, 0, 4, 4, 99, paint.red);
      break;
    }
    case Icon::Check:  // a list, its first line done
      box_(0, 0, 25, 30, 5, c.ink);
      for (int i = 0; i < 3; i++) {
        box_(-6, -8 + i * 8, 5.4f, 5.4f, 99, i < 2 ? c.disc : c.tint);
        line(0, -8 + i * 8, i == 2 ? 5 : 8, -8 + i * 8, 2.4f, i < 2 ? c.shade : c.tint);
      }
      break;
    case Icon::Pencil:  // a pencil on a sheet
      box_(-2, 1, 24, 29, 4, PAPER);
      for (int i = 0; i < 3; i++) line(-9, -6 + i * 6, i == 2 ? -3 : 1, -6 + i * 6, 2, c.shade);
      line(3, 7, 13, -8, 6, paint.red);
      tri(-1, 13.5f, 0.3f, 5.6f, 5.8f, 9, c.ink);
      break;
    case Icon::Palette:  // a painter's, four paints and a thumb hole
      box_(0, 0, 33, 28, 14, c.ink);
      box_(-10, 1.5f, 6, 6, 99, paint.red);
      box_(-5.5f, -6.5f, 6, 6, 99, paint.amber);
      box_(3, -8, 6, 6, 99, paint.green);
      box_(10, -2.5f, 6, 6, 99, paint.blue);
      box_(3.5f, 6.5f, 8.5f, 6.5f, 99, c.disc);
      break;
    case Icon::Wallet:
      line(-9, -10, 7, -10, 7, paint.green);  // a note standing out of it
      box_(0, 2, 29, 21, 5, c.ink);
      box_(9, 2, 13, 10, 4, c.tint);
      box_(7, 2, 4.4f, 4.4f, 99, c.shade);
      break;
    case Icon::Partly:
      box_(6, -6, 16, 16, 99, paint.yellow);
      for (int i = 0; i < 6; i++) {
        float a = PI * (-0.95f + i * 0.25f);
        line(6 + cosf(a) * 11, -6 + sinf(a) * 11, 6 + cosf(a) * 13.5f, -6 + sinf(a) * 13.5f, 2.4f, paint.yellow);
      }
      box_(-9, 6, 12, 12, 99, c.ink);
      box_(-1, 2, 16, 16, 99, c.ink);
      box_(7.5f, 6.5f, 11, 11, 99, c.ink);
      box_(-0.5f, 9, 24, 6, 3, c.ink);
      break;
    case Icon::Qr:  // two cards, the owl on the front one
      box_(5, -5, 24, 19, 4, c.tint);
      box_(-2, 3, 27, 20, 4, c.ink);
      box_(-8, 1, 6, 6, 99, c.disc);
      box_(-2, 1, 6, 6, 99, c.disc);
      box_(-8, 1, 2.4f, 2.4f, 99, c.ink);
      box_(-2, 1, 2.4f, 2.4f, 99, c.ink);
      tri(-6.6f, 4.5f, -3.4f, 4.5f, -5, 7.5f, paint.amber);
      line(4, 0, 8.5f, 0, 2.2f, c.tint);
      line(4, 5, 8.5f, 5, 2.2f, c.tint);
      break;
    case Icon::Computer:  // a laptop, its load in dots
      box_(0, -4, 28, 20, 3, c.ink);
      box_(0, -4, 23, 15, 1.5f, slate);
      for (int x = 0; x < 4; x++)
        for (int y = 0; y <= x % 3; y++) box_(-7.5f + x * 5, 0.5f - y * 4.5f, 3.2f, 3.2f, 99, x == 2 ? paint.yellow : c.ink);
      box_(0, 9, 34, 4, 2, c.ink);
      break;
    case Icon::Torch:  // held up, and lit
      tri(-14, -16, 14, -16, -6, -3, paint.yellow);
      tri(14, -16, 6, -3, -6, -3, paint.yellow);
      box_(0, -1, 16, 6, 2, c.ink);
      box_(0, 9, 10, 17, 3, c.ink);
      box_(0, 7, 3.6f, 6, 2, c.disc);
      break;
    case Icon::Sun:
    case Icon::Star:
    case Icon::Moon:
      drawIcon(l, icon, cx, cy, k * 1.15f, paint.yellow, c.disc);
      break;
    default: drawIcon(l, icon, cx, cy, k * 1.15f, c.ink, c.disc);
  }
}

// Working a tone out takes a while, and a page draws in several bands: the ones on screen are kept.
const AppTone& toneOf(uint32_t data) {
  static struct {
    uint32_t key;
    AppTone tone;
  } kept[24];
  static uint8_t next;
  uint32_t key = (data & 0xFFFFFF) | 0x80000000u;  // the kind and the hue; the icon does not matter
  for (auto& slot : kept)
    if (slot.key == key) return slot.tone;
  auto& slot = kept[next++ % 24];
  slot.key = key;
  slot.tone = appTone((AppTone::Kind)(data >> 16 & 0xFF), data & 0xFFFF);
  return slot.tone;
}

void draw(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  drawApp(lv_event_get_layer(e), (Icon)(data >> 24), a.x1 + size / 2, a.y1 + size / 2, size / 48.0f, toneOf(data));
}

}  // namespace

lv_obj_t* appTile(lv_obj_t* parent, int x, int y, int size, Icon icon, const char* name) {
  if (paperTheme()) return iconTile(parent, x, y, size, darkTheme() ? APP_DISC : INK, icon);
  Look look = lookOf(icon);
  if (name && icon == Icon::Code) look = {AppTone::Vivid, (int16_t)appHue(name)};
  uint32_t data = (uint32_t)icon << 24 | (uint32_t)look.kind << 16 | (uint32_t)look.hue;
  lv_obj_t* t = box(parent, x, y, size, size, toneOf(data).disc, LV_RADIUS_CIRCLE);
  lv_obj_add_event_cb(t, draw, LV_EVENT_DRAW_MAIN_END, (void*)(uintptr_t)data);
  return t;
}

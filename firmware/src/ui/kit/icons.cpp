// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/kit/icons.h"

#include "core/look/theme.h"
#include "ui/kit/draw.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

// Drawn on a 32 x 32 grid around (cx, cy); k scales it. `cut` is the colour behind, for holes.
struct IconPen {
  lv_layer_t* l;
  float cx, cy, k;
  uint32_t ink, cut;
  void box(float x, float y, float w, float h, float r, uint32_t c) const {
    shape(l, cx + x * k, cy + y * k, w * k, h * k, c, r >= 99 ? LV_RADIUS_CIRCLE : lroundf(r * k));
  }
  void line(float x1, float y1, float x2, float y2, float w, uint32_t c) const {
    stroke(l, cx + x1 * k, cy + y1 * k, cx + x2 * k, cy + y2 * k, max(1L, lroundf(w * k)), c);
  }
  void tri(float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c) const {
    triangle(l, cx + x1 * k, cy + y1 * k, cx + x2 * k, cy + y2 * k, cx + x3 * k, cy + y3 * k, c);
  }
};

static void weatherIcon(const IconPen& pen, Icon icon) {
  float up = icon == Icon::Rain || icon == Icon::Snow || icon == Icon::Storm || icon == Icon::Fog ? -4.0f : 1.0f;
  if (icon == Icon::Partly) {  // the sun behind it, to the upper left
    pen.box(-5, -6, 9, 9, 99, pen.ink);
    for (int i = 0; i < 5; i++) {
      float a = PI * (0.75f + i * 0.25f);
      pen.line(-5 + cosf(a) * 7, -6 + sinf(a) * 7, -5 + cosf(a) * 10, -6 + sinf(a) * 10, 2.0f, pen.ink);
    }
    pen.box(3, 4, 16, 9, 4.5f, pen.cut);  // a rim of the background around the cloud
  }
  float x = icon == Icon::Partly ? 3.0f : 0.0f, y = icon == Icon::Partly ? 3.0f : up;
  float s = icon == Icon::Partly ? 0.72f : 1.0f;
  pen.box(x - 5.5f * s, y + 2 * s, 9 * s, 9 * s, 99, pen.ink);
  pen.box(x, y - 2 * s, 12 * s, 12 * s, 99, pen.ink);
  pen.box(x + 6 * s, y + 2 * s, 9 * s, 9 * s, 99, pen.ink);
  pen.box(x + 0.5f * s, y + 4 * s, 18 * s, 7 * s, 3.5f * s, pen.ink);
  if (icon == Icon::Rain) {
    for (int i = -1; i <= 1; i++) pen.line(i * 6 - 1, 8, i * 6 - 3, 13, 2.2f, pen.ink);
  } else if (icon == Icon::Snow) {
    for (int i = -1; i <= 1; i++) pen.box(i * 6, 11, 3.4f, 3.4f, 99, pen.ink);
  } else if (icon == Icon::Storm) {
    pen.tri(1.5f, 6, -3, 12, 1, 12, pen.ink);
    pen.tri(-1, 10, 4, 10, -1.5f, 17, pen.ink);
  } else if (icon == Icon::Fog) {
    pen.line(-9, 9, 9, 9, 2.2f, pen.ink);
    pen.line(-6, 13, 12, 13, 2.2f, pen.ink);
  }
}

static void stampIcon(const IconPen& pen, Icon icon) {
  pen.box(0, 0, 26, 26, 4, pen.ink);  // the stamp, with its edge worn into small notches
  for (int i = -3; i <= 3; i++) {
    float p = i * 3.5f;
    pen.box(p, -13, 2, 2, 99, pen.cut), pen.box(p, 13, 2, 2, 99, pen.cut), pen.box(-13, p, 2, 2, 99, pen.cut), pen.box(13, p, 2, 2, 99, pen.cut);
  }
  pen.box(0, 0, 21, 21, 3, pen.cut);
  pen.tri(-8.6f, -9, -4.2f, -8.2f, -8.6f, -4.6f, pen.ink);  // ear tufts
  pen.tri(8.6f, -9, 4.2f, -8.2f, 8.6f, -4.6f, pen.ink);
  for (int side = -1; side <= 1; side += 2) {  // eyes: a ring and a pupil
    pen.box(side * 4.4f, -3.2f, 8, 8, 99, pen.ink);
    pen.box(side * 4.4f, -3.2f, 4.2f, 4.2f, 99, pen.cut);
    pen.box(side * 4.4f, -3.2f, 2, 2, 99, pen.ink);
  }
  pen.tri(-1.4f, 0.4f, 1.4f, 0.4f, 0, 3.2f, pen.ink);  // beak
  switch (icon) {
    case Icon::StampTie:
      pen.tri(-3.6f, 5, -3.6f, 8.6f, -0.5f, 6.8f, pen.ink);
      pen.tri(3.6f, 5, 3.6f, 8.6f, 0.5f, 6.8f, pen.ink);
      pen.box(0, 6.8f, 1.8f, 1.8f, 0.5f, pen.ink);
      break;
    case Icon::StampGlobe:
      pen.box(0, 6.8f, 6, 6, 99, pen.ink);
      pen.box(0, 6.8f, 3.8f, 3.8f, 99, pen.cut);
      pen.line(-3, 6.8f, 3, 6.8f, 0.8f, pen.ink);
      break;
    case Icon::StampMail:
      pen.box(0, 6.8f, 8, 5, 0.8f, pen.ink);
      pen.line(-3.4f, 5.3f, 0, 7.4f, 0.9f, pen.cut);
      pen.line(3.4f, 5.3f, 0, 7.4f, 0.9f, pen.cut);
      break;
    case Icon::StampNote:
      pen.line(-3.4f, 5, 3.4f, 5, 1, pen.ink);
      pen.line(-3.4f, 6.8f, 3.4f, 6.8f, 1, pen.ink);
      pen.line(-3.4f, 8.6f, 1, 8.6f, 1, pen.ink);
      break;
    case Icon::StampCoin:
      pen.box(0, 6.8f, 6.6f, 6.6f, 99, pen.ink);
      pen.box(0, 6.8f, 3.6f, 3.6f, 99, pen.cut);
      pen.box(0, 6.8f, 1.4f, 1.4f, 99, pen.ink);
      break;
    case Icon::StampMusic:
      pen.box(-1.6f, 8, 3.4f, 3, 99, pen.ink);
      pen.line(-0.2f, 8, -0.2f, 4.2f, 1, pen.ink);
      pen.line(-0.2f, 4.2f, 2.8f, 5.4f, 1, pen.ink);
      break;
    default: break;  // the plain stamp
  }
}

void drawIcon(lv_layer_t* l, Icon icon, float cx, float cy, float k, uint32_t ink, uint32_t cut) {
  const IconPen pen = {l, cx, cy, k, ink, cut};
  switch (icon) {
    case Icon::Inbox:
      pen.box(0, 1, 24, 17, 4, pen.ink);
      pen.line(-10, -5, 0, 3, 2.4f, pen.cut);
      pen.line(10, -5, 0, 3, 2.4f, pen.cut);
      break;
    case Icon::Agents:  // a spark
      pen.tri(0, -13, -3.5f, -3.5f, 3.5f, -3.5f, pen.ink);
      pen.tri(0, 13, -3.5f, 3.5f, 3.5f, 3.5f, pen.ink);
      pen.tri(-13, 0, -3.5f, -3.5f, -3.5f, 3.5f, pen.ink);
      pen.tri(13, 0, 3.5f, -3.5f, 3.5f, 3.5f, pen.ink);
      pen.box(0, 0, 8, 8, 0, pen.ink);
      pen.box(9, -9, 4, 4, 99, pen.ink);
      break;
    case Icon::Remote:  // previous, play, next
      pen.tri(-5, -9, -5, 9, 8, 0, pen.ink);
      pen.box(11, 0, 3, 18, 1.5f, pen.ink);
      pen.box(-11, 0, 3, 18, 1.5f, pen.ink);
      break;
    case Icon::Mic:
      pen.box(0, -5, 10, 17, 99, pen.ink);
      pen.line(-9, -2, -8, 3, 2.4f, pen.ink);
      pen.line(9, -2, 8, 3, 2.4f, pen.ink);
      pen.line(-8, 3, 0, 8, 2.4f, pen.ink);
      pen.line(8, 3, 0, 8, 2.4f, pen.ink);
      pen.line(0, 8, 0, 12, 2.4f, pen.ink);
      pen.line(-5, 12, 5, 12, 2.4f, pen.ink);
      break;
    case Icon::Folder:
      pen.box(-5, -7, 12, 6, 2, pen.ink);
      pen.box(0, 2, 24, 17, 4, pen.ink);
      pen.line(-9, -2, 9, -2, 1.6f, pen.cut);
      break;
    case Icon::Play:  // game pad
      pen.box(0, 1, 28, 17, 8, pen.ink);
      pen.box(-7, 0, 9, 3, 1, pen.cut);
      pen.box(-7, 0, 3, 9, 1, pen.cut);
      pen.box(6, -2, 4, 4, 99, pen.cut);
      pen.box(10, 3, 4, 4, 99, pen.cut);
      break;
    case Icon::Owl:
      pen.tri(-12, -4, -11, -14, -3, -9, pen.ink);
      pen.tri(12, -4, 11, -14, 3, -9, pen.ink);
      pen.box(0, 1, 24, 24, 11, pen.ink);
      pen.box(-5.5f, -2, 9, 9, 99, pen.cut);
      pen.box(5.5f, -2, 9, 9, 99, pen.cut);
      pen.box(-5.5f, -2, 3.5f, 3.5f, 99, pen.ink);
      pen.box(5.5f, -2, 3.5f, 3.5f, 99, pen.ink);
      pen.tri(-2.5f, 3, 2.5f, 3, 0, 7.5f, pen.cut);
      break;
    case Icon::Settings:
      for (int i = 0; i < 8; i++) {
        float a = i * PI / 4;
        pen.line(cosf(a) * 7, sinf(a) * 7, cosf(a) * 11.5f, sinf(a) * 11.5f, 5, pen.ink);
      }
      pen.box(0, 0, 18, 18, 99, pen.ink);
      pen.box(0, 0, 7, 7, 99, pen.cut);
      break;
    case Icon::Apps:
      for (int x = -1; x <= 1; x += 2)
        for (int y = -1; y <= 1; y += 2) pen.box(x * 6, y * 6, 9, 9, 3, pen.ink);
      break;
    case Icon::Sun:
      pen.box(0, 0, 11, 11, 99, pen.ink);
      for (int i = 0; i < 8; i++) {
        float a = i * PI / 4;
        pen.line(cosf(a) * 9, sinf(a) * 9, cosf(a) * 12, sinf(a) * 12, 2.6f, pen.ink);
      }
      break;
    case Icon::Speaker:
      pen.box(-8, 0, 6, 10, 1, pen.ink);
      pen.tri(-7, -4, 2, -11, 2, 11, pen.ink);
      pen.tri(-7, -4, -7, 4, 2, 11, pen.ink);
      pen.line(7, -5, 7, 5, 2.4f, pen.ink);
      pen.line(11, -8, 11, 8, 2.4f, pen.ink);
      break;
    case Icon::Bell:
      pen.box(0, -2, 17, 18, 8, pen.ink);
      pen.box(0, 6, 22, 5, 2, pen.ink);
      pen.box(0, 11, 7, 5, 99, pen.ink);
      pen.box(0, -12, 4, 4, 99, pen.ink);
      break;
    case Icon::Battery:
      pen.box(-1, 0, 24, 14, 4, pen.ink);
      pen.box(-1, 0, 19, 9, 2, pen.cut);
      pen.box(-4, 0, 11, 5, 1, pen.ink);
      pen.box(13, 0, 3, 6, 1, pen.ink);
      break;
    case Icon::Card:  // memory card
      pen.box(1, 2, 18, 22, 3, pen.ink);
      pen.tri(-8, -9, -2, -12, -2, -5, pen.ink);
      for (int i = 0; i < 3; i++) pen.box(-3 + i * 5, -5, 2.4f, 6, 1, pen.cut);
      break;
    case Icon::Info:
      pen.box(0, 0, 24, 24, 99, pen.ink);
      pen.box(0, -6, 4, 4, 99, pen.cut);
      pen.box(0, 3, 4, 11, 2, pen.cut);
      break;
    case Icon::Bluetooth:
      pen.line(0, -12, 0, 12, 2.6f, pen.ink);
      pen.line(0, -12, 7, -6, 2.6f, pen.ink);
      pen.line(7, -6, -7, 6, 2.6f, pen.ink);
      pen.line(-7, -6, 7, 6, 2.6f, pen.ink);
      pen.line(7, 6, 0, 12, 2.6f, pen.ink);
      break;
    case Icon::Check:
      pen.box(0, 0, 24, 24, 7, pen.ink);
      pen.line(-6, 0, -2, 5, 3.4f, pen.cut);
      pen.line(-2, 5, 7, -5, 3.4f, pen.cut);
      break;
    case Icon::Wallet:
      pen.box(0, 1, 26, 20, 5, pen.ink);
      pen.line(-9, -12, 7, -12, 3, pen.ink);  // a note standing out of it
      pen.box(7, 2, 12, 9, 3, pen.cut);
      pen.box(6, 2, 4, 4, 99, pen.ink);
      break;
    case Icon::Text:
      pen.box(0, 0, 20, 24, 3, pen.ink);
      for (int i = 0; i < 4; i++) pen.line(-6, -6 + i * 4.5f, i == 3 ? 1 : 6, -6 + i * 4.5f, 2, pen.cut);
      break;
    case Icon::Calc:
      pen.box(0, 0, 22, 26, 5, pen.ink);
      pen.box(0, -7, 16, 6, 2, pen.cut);
      for (int x = 0; x < 3; x++)
        for (int y = 0; y < 2; y++) pen.box(-5.5f + x * 5.5f, 2 + y * 6, 3.6f, 3.6f, 99, pen.cut);
      break;
    case Icon::Computer:  // a laptop
      pen.box(0, -3, 24, 17, 3, pen.ink);
      pen.box(0, -3, 18, 11, 1.5f, pen.cut);
      pen.box(0, 9, 30, 4, 2, pen.ink);
      break;
    case Icon::Torch:
      pen.box(0, -7, 18, 8, 2, pen.ink);
      pen.box(0, 5, 10, 18, 3, pen.ink);
      pen.box(0, 2, 3.4f, 6, 2, pen.cut);
      break;
    case Icon::Camera:
      pen.box(0, 2, 24, 16, 4, pen.ink);
      pen.box(-5, -7, 8, 5, 2, pen.ink);
      pen.box(0, 2, 10, 10, 99, pen.cut);
      pen.box(0, 2, 5, 5, 99, pen.ink);
      break;
    case Icon::Cloud:
    case Icon::Partly:
    case Icon::Fog:
    case Icon::Rain:
    case Icon::Snow:
    case Icon::Storm: weatherIcon(pen, icon); break;
    case Icon::Globe:
      pen.box(0, 0, 24, 24, 99, pen.ink);
      pen.box(0, 0, 14, 24, 99, pen.cut);  // a meridian: the ring that is left is its line
      pen.box(0, 0, 11.6f, 24, 99, pen.ink);
      pen.line(-12, 0, 12, 0, 1.8f, pen.cut);
      pen.line(-10, -6.5f, 10, -6.5f, 1.6f, pen.cut);
      pen.line(-10, 6.5f, 10, 6.5f, 1.6f, pen.cut);
      pen.line(0, -12, 0, 12, 1.8f, pen.cut);
      break;
    case Icon::Qr:  // the plain owl stamp: the Cards app
    case Icon::StampTie:
    case Icon::StampGlobe:
    case Icon::StampMail:
    case Icon::StampNote:
    case Icon::StampCoin:
    case Icon::StampMusic: stampIcon(pen, icon); break;
    case Icon::Chat:
      pen.box(0, -1, 26, 18, 7, pen.ink);
      pen.tri(-8, 6, -1, 6, -9, 13, pen.ink);
      for (int i = -1; i <= 1; i++) pen.box(i * 6.5f, -1, 3.2f, 3.2f, 99, pen.cut);
      break;
    case Icon::Moon:
      for (float y = -12; y < 12; y += 1.0f / pen.k) {
        float mid = y + 0.5f / pen.k, half = sqrtf(max(0.0f, 144 - mid * mid));
        float bite = 100 - (mid + 5) * (mid + 5);  // the circle that takes the top right away
        float right = bite > 0 ? min(half, 6 - sqrtf(bite)) : half;
        if (right > -half) pen.box((right - half) / 2, mid, right + half, 1.3f / pen.k, 0, pen.ink);
      }
      break;
    case Icon::Dice:
      pen.box(0, 0, 24, 24, 6, pen.ink);
      for (int i = -1; i <= 1; i++) pen.box(i * 6, i * 6, 4.5f, 4.5f, 99, pen.cut);
      break;
    case Icon::Ball:
      pen.box(0, 0, 24, 24, 99, pen.ink);
      pen.box(-4.5f, -4.5f, 7, 7, 99, pen.cut);
      break;
    case Icon::Pencil:
      pen.line(-6, 6, 8, -8, 7, pen.ink);
      pen.tri(-12, 12, -9, 3, -3, 9, pen.ink);
      pen.line(2.5f, -8, 8, -2.5f, 1.8f, pen.cut);
      break;
    case Icon::Palette:  // a painter's, with its thumb hole
      pen.box(0, 0, 28, 24, 12, pen.ink);
      pen.box(-7, -1, 4.5f, 4.5f, 99, pen.cut);
      pen.box(-1, -6, 4.5f, 4.5f, 99, pen.cut);
      pen.box(6, -3, 4.5f, 4.5f, 99, pen.cut);
      pen.box(4, 6, 7, 6, 99, pen.cut);
      break;
    case Icon::Heart:
      pen.box(-5.5f, -3, 13, 13, 99, pen.ink);
      pen.box(5.5f, -3, 13, 13, 99, pen.ink);
      pen.tri(-11.6f, -0.5f, 11.6f, -0.5f, 0, 12, pen.ink);
      break;
    case Icon::Star:
      for (int i = 0; i < 5; i++) {
        float a = i * 2 * PI / 5 - PI / 2, side = PI / 5, inner = 5.6f;
        float tx = cosf(a) * 13, ty = sinf(a) * 13;
        float lx = cosf(a - side) * inner, ly = sinf(a - side) * inner;
        float rx = cosf(a + side) * inner, ry = sinf(a + side) * inner;
        // each point reaches into the middle, so no seam shows where they meet it
        pen.tri(tx, ty, tx + (lx - tx) * 1.25f, ty + (ly - ty) * 1.25f, tx + (rx - tx) * 1.25f,
            ty + (ry - ty) * 1.25f, pen.ink);
      }
      pen.box(0, 0, 10, 10, 99, pen.ink);
      break;
    case Icon::Timer:
      pen.box(0, 2, 24, 24, 99, pen.ink);
      pen.box(0, 2, 17, 17, 99, pen.cut);
      pen.line(0, 2, 0, -4, 3, pen.ink);
      pen.line(0, 2, 5, 4, 3, pen.ink);
      pen.box(0, -13, 8, 3.5f, 1, pen.ink);
      break;
    case Icon::Clock:
      pen.box(0, 0, 26, 26, 99, pen.ink);
      pen.box(0, 0, 19, 19, 99, pen.cut);
      pen.line(0, 0, 0, -6, 3, pen.ink);
      pen.line(0, 0, 5, 0, 3, pen.ink);
      break;
    case Icon::Code:
      pen.line(-6, -7, -13, 0, 3.4f, pen.ink);
      pen.line(-13, 0, -6, 7, 3.4f, pen.ink);
      pen.line(6, -7, 13, 0, 3.4f, pen.ink);
      pen.line(13, 0, 6, 7, 3.4f, pen.ink);
      pen.line(3, -11, -3, 11, 3, pen.ink);
      break;
    case Icon::Wifi:
      for (int ring = 0; ring < 3; ring++) {
        float r = 7 + ring * 6.5f;
        for (int a = -45; a < 45; a += 15)
          pen.line(sinf(a * PI / 180) * r, 9 - cosf(a * PI / 180) * r, sinf((a + 15) * PI / 180) * r,
               9 - cosf((a + 15) * PI / 180) * r, 3.2f, pen.ink);
      }
      pen.box(0, 9, 5, 5, 99, pen.ink);
      break;
    case Icon::Wave: {
      static const uint8_t h[] = {8, 16, 24, 13, 19, 9};
      for (int i = 0; i < 6; i++) pen.box(-12.5f + i * 5, 0, 3, h[i], 1.5f, pen.ink);
      break;
    }
  }
}

// The one red detail on a white app icon.
static void accent(lv_layer_t* l, Icon icon, float cx, float cy, float k) {
  auto dot = [&](float x, float y, float w, float h, float r) {
    shape(l, cx + x * k, cy + y * k, w * k, h * k, SIGNAL, r >= 99 ? LV_RADIUS_CIRCLE : lroundf(r * k));
  };
  switch (icon) {
    case Icon::Inbox: dot(10, -8, 9, 9, 99); break;
    case Icon::Agents: dot(9, -9, 5, 5, 99); break;
    case Icon::Remote: dot(11, 0, 3, 18, 1.5f); dot(-11, 0, 3, 18, 1.5f); break;
    case Icon::Mic: dot(0, -5, 10, 17, 99); break;
    case Icon::Folder: dot(-5, -7, 12, 5, 2); break;
    case Icon::Play: dot(6, -2, 4, 4, 99); dot(10, 3, 4, 4, 99); break;
    case Icon::Owl: dot(-5.5f, -2, 4, 4, 99); dot(5.5f, -2, 4, 4, 99); break;
    case Icon::Settings: dot(0, 0, 6, 6, 99); break;
    case Icon::Apps: dot(6, -6, 9, 9, 3); break;
    case Icon::Calc: dot(5.5f, 8, 3.8f, 3.8f, 99); break;
    case Icon::Timer: dot(0, -13, 8, 3.5f, 1); break;
    case Icon::Clock: dot(0, 0, 4.5f, 4.5f, 99); break;
    case Icon::Code: stroke(l, cx + 3 * k, cy - 11 * k, cx - 3 * k, cy + 11 * k, lroundf(3 * k), SIGNAL); break;
    case Icon::Wifi: dot(0, 9, 6, 6, 99); break;
    case Icon::Dice: dot(0, 0, 4.5f, 4.5f, 99); break;
    case Icon::Ball: dot(-4.5f, -4.5f, 7, 7, 99); break;
    case Icon::Pencil: dot(8, -8, 6, 6, 99); break;
    case Icon::Computer: dot(0, -3, 5, 5, 99); break;
    case Icon::Palette: dot(-1, -6, 4.5f, 4.5f, 99); break;
    default: break;
  }
}

static void drawTileIcon(lv_event_t* e) {
  lv_obj_t* o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  uint32_t bg = data & 0xFFFFFF;
  float cx = a.x1 + size / 2, cy = a.y1 + size / 2, k = size / 48.0f;
  Icon icon = (Icon)(data >> 24);
  bool app = bg == APP_DISC || bg == INK;
  drawIcon(lv_event_get_layer(e), icon, cx, cy, k, bg == APP_DISC ? INK : bg == SIGNAL || bg == INK ? PAPER : SIGNAL,
           bg);
  if (app) accent(lv_event_get_layer(e), icon, cx, cy, k);
}

static void drawColourIcon(lv_event_t* e) {
  lv_obj_t* o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  uint32_t bg = data & 0xFFFFFF;
  // How bright the eye finds the colour, 0..255: dark ink on light discs.
  int light = (((bg >> 16) & 255) * 30 + ((bg >> 8) & 255) * 59 + (bg & 255) * 11) / 100;
  drawIcon(lv_event_get_layer(e), (Icon)(data >> 24), a.x1 + size / 2, a.y1 + size / 2, size / 48.0f,
           light > 150 ? INK : PAPER, bg);
}

lv_obj_t* colourTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon) {
  lv_obj_t* t = box(parent, x, y, size, size, colour, LV_RADIUS_CIRCLE);
  lv_obj_add_event_cb(t, drawColourIcon, LV_EVENT_DRAW_MAIN_END,
                      (void*)(uintptr_t)((uint32_t)icon << 24 | colour));
  return t;
}

bool iconByName(const char* name, Icon& icon) {
  static const struct {
    const char* name;
    Icon icon;
  } NAMES[] = {
      {"dice", Icon::Dice},     {"ball", Icon::Ball},       {"pencil", Icon::Pencil},  {"heart", Icon::Heart},
      {"star", Icon::Star},     {"game", Icon::Play},       {"music", Icon::Remote},   {"mic", Icon::Mic},
      {"folder", Icon::Folder}, {"owl", Icon::Owl},         {"gear", Icon::Settings},  {"sun", Icon::Sun},
      {"moon", Icon::Moon},     {"bell", Icon::Bell},       {"torch", Icon::Torch},    {"timer", Icon::Timer},
      {"calc", Icon::Calc},     {"code", Icon::Code},       {"wifi", Icon::Wifi},      {"mail", Icon::Inbox},
      {"spark", Icon::Agents},  {"speaker", Icon::Speaker}, {"bluetooth", Icon::Bluetooth},
      {"palette", Icon::Palette}, {"computer", Icon::Computer},
  };
  for (const auto& entry : NAMES)
    if (strcasecmp(name, entry.name) == 0) {
      icon = entry.icon;
      return true;
    }
  return false;
}

lv_obj_t* iconTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon) {
  lv_obj_t* t = box(parent, x, y, size, size, colour, LV_RADIUS_CIRCLE);
  lv_obj_add_event_cb(t, drawTileIcon, LV_EVENT_DRAW_MAIN_END,
                      (void*)(uintptr_t)((uint32_t)icon << 24 | colour));
  return t;
}

static void drawGlyph(lv_event_t* e) {
  lv_obj_t* o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  drawIcon(lv_event_get_layer(e), (Icon)(data >> 24), a.x1 + size / 2, a.y1 + size / 2, size / 32.0f, data & 0xFFFFFF, pal->card);
}

lv_obj_t* glyph(lv_obj_t* parent, int x, int y, int size, uint32_t ink, Icon icon) {
  lv_obj_t* g = box(parent, x, y, size, size, pal->card, 0);
  lv_obj_set_style_bg_opa(g, LV_OPA_TRANSP, 0);
  lv_obj_set_clickable(g, false);  // the card under it takes the tap
  lv_obj_add_event_cb(g, drawGlyph, LV_EVENT_DRAW_MAIN_END, (void*)(uintptr_t)((uint32_t)icon << 24 | (ink & 0xFFFFFF)));
  return g;
}

lv_obj_t* appBadge(lv_obj_t* parent, int x, int y, int size, const String& app, bool urgent) {
  uint32_t fill = urgent ? SIGNAL : pal->text;
  if (app == "Agent") return colourTile(parent, x, y, size, fill, Icon::Agents);
  if (app == "Usage") return colourTile(parent, x, y, size, fill, Icon::Battery);
  if (app == "Bluetooth") return colourTile(parent, x, y, size, fill, Icon::Bluetooth);
  if (app == "Alarm" || app == "Timer") return colourTile(parent, x, y, size, fill, Icon::Clock);
  lv_obj_t* o = box(parent, x, y, size, size, fill, LV_RADIUS_CIRCLE);
  size_t n = 1;  // the first letter, whole
  while (n < app.length() && (app[n] & 0xC0) == 0x80) n++;
  String initial = app.substring(0, n);
  initial.toUpperCase();
  lv_obj_center(label(o, initial, size >= 32 ? &owlyFont20 : &owlyFont14, urgent ? PAPER : pal->bg, 0, 0));
  return o;
}

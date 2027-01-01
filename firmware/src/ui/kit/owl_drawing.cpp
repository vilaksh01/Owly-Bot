// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/kit/owl_drawing.h"

#include <Arduino.h>

#include "core/owl/pet_rules.h"
#include "core/settings.h"
#include "core/look/theme.h"
#include "ui/kit/dots.h"
#include "ui/kit/draw.h"

OwlPose idlePose() {
  uint32_t now = millis();
  OwlPose p;
  p.bob = sinf(now / 450.0f) * 1.8f;
  p.lookX = sinf(now / 1100.0f);
  p.open = (now % 3400) < 150 ? 0.12f : 1.0f;
  p.wear = cfg.wear;
  return p;
}

static bool inTriangle(float px, float py, float ax, float ay, float bx, float by, float cx, float cy) {
  float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by), d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy),
        d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
  return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
}

// Whether the bird is there, seen from its middle, and not an eye.
static bool dotted(float u, float v, float flap) {
  float qx = max(fabsf(u) - 2.0f, 0.0f), qy = max(fabsf(v - 1) - 4.0f, 0.0f);
  float wx = (u - 24) / 6.5f, wy = (v - (9 - flap)) / 13.5f;
  bool body = qx * qx + qy * qy <= 23 * 23, wing = wx * wx + wy * wy <= 1, ear = inTriangle(u, v, 24, -12, 22, -32, 6, -22);
  float ex = u - 11.5f, ey = v + 7;
  return (body || wing || ear) && ex * ex + ey * ey > 13.5f * 13.5f;
}

// Those dots as one mask: drawn one by one they were half the work of a frame. Kept for two owls, as friends meet.
static const DotMask& halfMask(float k, float flap) {
  static struct {
    DotMask mask;
    float k = 0;
    int beat = 0;
  } kept[2];
  static int next = 0;
  const int beat = lroundf(flap * 2);  // the wing moves in steps of half a pixel
  for (auto& one : kept)
    if (one.k == k && one.beat == beat) return one.mask;
  auto& one = kept[next ^= 1];
  one.k = k, one.beat = beat;
  if (!one.mask.clear(ceilf(34 * k), ceilf(66 * k))) return one.mask;
  const float step = max(4.0f, 4.7f * k);
  for (float dx = step * 0.45f; dx < 32 * k; dx += step)
    for (float dy = -32 * k; dy < 29 * k; dy += step)
      if (dotted(dx / k, dy / k, beat / 2.0f)) one.mask.dot(dx, dy + 34 * k, step * 0.76f);
  return one.mask;
}

// Replace the right half of the bird with round dots in the accent colour, the same
// texture as the dot-matrix headline.
static void dotHalf(lv_layer_t* layer, float x, float y, float k, uint32_t behind, float flap) {
  shape(layer, x + 17 * k, y - 2.5f * k, 34 * k, 62 * k, behind, 0);
  halfMask(k, flap).draw(layer, lroundf(x), lroundf(y - 34 * k), SIGNAL);
}

// What it has on, drawn around the head (ears reach 32 above the middle, the neck is at 16).
static void drawWear(lv_layer_t* layer, float x, float y, float k, int wear) {
  const uint32_t gold = 0xFFC531, pink = 0xFF7BB5, grey = 0x8B8B96;
  const uint32_t deep = SIGNAL >> 1 & 0x7F7F7F;  // the accent in shadow
  auto tri = [&](float ax, float ay, float bx, float by, float cx, float cy, uint32_t colour) {
    triangle(layer, x + ax * k, y + ay * k, x + bx * k, y + by * k, x + cx * k, y + cy * k, colour);
  };
  auto dot = [&](float dx, float dy, float w, float h, uint32_t colour, int r = LV_RADIUS_CIRCLE) {
    shape(layer, x + dx * k, y + dy * k, w * k, h * k, colour, r == LV_RADIUS_CIRCLE ? r : lroundf(r * k));
  };
  switch (wear) {
    case WEAR_CAP:  // crown of the cap, a band under it and the peak out to one side
      dot(0, -26, 30, 17, SIGNAL, 9), dot(0, -19, 32, 5, deep, 2), dot(19, -18, 17, 5, deep, 2),
          dot(0, -35, 6, 5, deep);
      break;
    case WEAR_BOW:  // a shaded edge keeps it clear of the dots behind
      tri(-16, 11, -16, 29, 2, 20, deep), tri(16, 11, 16, 29, -2, 20, deep);
      tri(-13, 14, -13, 26, 0, 20, SIGNAL), tri(13, 14, 13, 26, 0, 20, SIGNAL), dot(0, 20, 8, 9, deep);
      break;
    case WEAR_FLOWER:
      for (int i = 0; i < 5; i++) dot(19 + cosf(i * 1.256f) * 5, -24 + sinf(i * 1.256f) * 5, 8, 8, pink);
      dot(19, -24, 7, 7, gold);
      break;
    case WEAR_SCARF:
      dot(13, 27, 11, 18, SIGNAL, 3), dot(13, 33, 11, 3, deep, 0), dot(0, 18, 42, 11, SIGNAL, 5);
      dot(-11, 18, 5, 11, deep, 0), dot(1, 18, 5, 11, deep, 0);
      break;
    case WEAR_PARTY:
      tri(-12, -23, 12, -23, 2, -47, SIGNAL), dot(2, -47, 7, 7, PAPER), dot(0, -23, 26, 4, gold);
      break;
    case WEAR_PHONES: {
      for (int i = 0; i < 10; i++) {  // the band, as an arc over the head
        float a = 3.1416f + i * 0.31416f, b = a + 0.31416f;
        stroke(layer, x + cosf(a) * 26 * k, y + (-8 + sinf(a) * 24) * k, x + cosf(b) * 26 * k,
               y + (-8 + sinf(b) * 24) * k, max(2L, lroundf(4 * k)), grey);
      }
      dot(-26, -4, 11, 20, SIGNAL), dot(26, -4, 11, 20, SIGNAL), dot(-26, -4, 4, 12, deep), dot(26, -4, 4, 12, deep);
      break;
    }
    case WEAR_CROWN:
      tri(-13, -26, -13, -41, -4, -28, gold), tri(-7, -27, 0, -44, 7, -27, gold), tri(13, -26, 13, -41, 4, -28, gold);
      dot(0, -26, 28, 7, gold, 2);
      break;
    default: break;
  }
}

void drawOwl(lv_layer_t* layer, float cx, float cy, float k, const OwlPose& p) {
  float x = cx + p.lean * k, y = cy + (p.bob + 3) * k;
  const uint32_t body = 0xF2F2F6, shade = 0xCFCFD9, night = 0x17171B, amber = 0xFFA21F;

  if (p.orbit)
    for (int i = 0; i < 3; i++) {
      float a = p.orbit / 420.0f - i * 0.42f, size = (6 - i * 1.4f) * k;
      shape(layer, cx + cosf(a) * 38 * k, cy + sinf(a) * 38 * k, size, size, SIGNAL);
    }
  shape(layer, cx - 9 * k, cy + 30 * k, 9 * k, 5 * k, amber);  // feet stay on the ground
  shape(layer, cx + 9 * k, cy + 30 * k, 9 * k, 5 * k, amber);
  triangle(layer, x - 24 * k, y - 12 * k, x - 22 * k, y - 32 * k, x - 6 * k, y - 22 * k, body);  // ears
  triangle(layer, x + 24 * k, y - 12 * k, x + 22 * k, y - 32 * k, x + 6 * k, y - 22 * k, body);
  shape(layer, x - 24 * k, y + (9 - p.flap) * k, 13 * k, 27 * k, shade);  // wings
  shape(layer, x + 24 * k, y + (9 - p.flap) * k, 13 * k, 27 * k, shade);
  shape(layer, x, y + 1 * k, 50 * k, 54 * k, body, lroundf(23 * k));
  shape(layer, x, y + 17 * k, 26 * k, 17 * k, shade);  // belly
  if (p.carve >= 0) dotHalf(layer, x, y, k, p.carve, p.flap);
  for (int side = -1; side <= 1; side += 2) {
    float ex = x + side * 11.5f * k, ey = y - 7 * k;
    if (p.wear == WEAR_GLASSES) shape(layer, ex, ey, 28 * k, 28 * k, SIGNAL);  // a rim round each eye
    shape(layer, ex, ey, 23 * k, 23 * k, night);
    if (p.love) {
      shape(layer, ex - 3.4f * k, ey - 1.5f * k, 8 * k, 8 * k, SIGNAL);
      shape(layer, ex + 3.4f * k, ey - 1.5f * k, 8 * k, 8 * k, SIGNAL);
      triangle(layer, ex - 7.2f * k, ey, ex + 7.2f * k, ey, ex, ey + 8 * k, SIGNAL);
    } else if (p.happy || p.wink == side) {  // closed, smiling
      stroke(layer, ex - 6 * k, ey + 2 * k, ex, ey - 3 * k, max(2L, lroundf(3 * k)), amber);
      stroke(layer, ex, ey - 3 * k, ex + 6 * k, ey + 2 * k, max(2L, lroundf(3 * k)), amber);
    } else if (p.dizzy) {
      float a = millis() / 90.0f * side;
      shape(layer, ex, ey, 14 * k, 14 * k, amber);
      shape(layer, ex, ey, 9 * k, 9 * k, night);
      shape(layer, ex + cosf(a) * 4 * k, ey + sinf(a) * 4 * k, 5 * k, 5 * k, amber);
    } else {
      float px = ex + p.lookX * 2.4f * k, py = ey + p.lookY * 2.4f * k;
      shape(layer, px, py, 15 * k, 15 * k * max(0.1f, p.open), amber);
      if (p.open > 0.5f) {
        shape(layer, px, py, 8 * k, 8 * k, night);
        shape(layer, px + 2 * k, py - 2 * k, 3.5f * k, 3.5f * k, PAPER);
      }
    }
    if (p.brow) {  // a lid that slants: down to the beak when cross, down outwards when sad
      float inner = ey - (p.brow > 0 ? 4 : 11) * k, outer = ey - (p.brow > 0 ? 11 : 4) * k;
      stroke(layer, ex - side * 11 * k, inner, ex + side * 11 * k, outer, max(2L, lroundf(5 * k)), body);
    }
  }
  // the beak: round at the top, drawn in to a point, shaded on one side
  shape(layer, x, y + 4.5f * k, 8 * k, 6 * k, amber);
  triangle(layer, x - 3.9f * k, y + 5 * k, x + 3.9f * k, y + 5 * k, x, y + 13 * k, amber);
  triangle(layer, x, y + 2.5f * k, x + 3.9f * k, y + 5 * k, x, y + 13 * k, 0xD98310);
  drawWear(layer, x, y, k, p.wear);
  if (p.sweat) {  // a bead of sweat, grey so it shows on white and black
    float fall = millis() / 40 % 9;
    shape(layer, x + 27 * k, y + (-14 + fall) * k, 7 * k, 7 * k, 0x9C9CA6);
    triangle(layer, x + 23.6f * k, y + (-15 + fall) * k, x + 30.4f * k, y + (-15 + fall) * k, x + 27 * k,
             y + (-23 + fall) * k, 0x9C9CA6);
  }
  if (p.alert) {
    shape(layer, cx + 28 * k, cy - 28 * k, 19 * k, 19 * k, 0xFF3B30);
    shape(layer, cx + 28 * k, cy - 30 * k, 3 * k, 8 * k, PAPER, 1);
    shape(layer, cx + 28 * k, cy - 23 * k, 3 * k, 3 * k, PAPER);
  }
}

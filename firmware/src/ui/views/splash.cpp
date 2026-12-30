// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Start-up animation: the word "Owly" is written in one stroke weight, then its letters
// become the bird. The O splits into two eyes, the w folds into the beak, the l and y rise
// into ear tufts. Everything is a polyline, so the change is a true vector morph.
#include <math.h>

#include "ui/views/splash.h"
#include "ui/ui_kit.h"

static const int POINTS = 25;
struct Path {
  float x[POINTS], y[POINTS];
};

// Spread the corners of a polyline evenly over POINTS points.
static Path polyline(const float (*v)[2], int n) {
  float length = 0;
  for (int i = 1; i < n; i++) length += hypotf(v[i][0] - v[i - 1][0], v[i][1] - v[i - 1][1]);
  Path p;
  int seg = 1;
  float done = 0;
  for (int i = 0; i < POINTS; i++) {
    float want = length * i / (POINTS - 1);
    float l = hypotf(v[seg][0] - v[seg - 1][0], v[seg][1] - v[seg - 1][1]);
    while (seg < n - 1 && done + l < want) {
      done += l;
      seg++;
      l = hypotf(v[seg][0] - v[seg - 1][0], v[seg][1] - v[seg - 1][1]);
    }
    float u = l > 0 ? fminf(1.0f, (want - done) / l) : 0;
    p.x[i] = v[seg - 1][0] + (v[seg][0] - v[seg - 1][0]) * u;
    p.y[i] = v[seg - 1][1] + (v[seg][1] - v[seg - 1][1]) * u;
  }
  return p;
}

static Path ring(float cx, float cy, float r) {
  Path p;
  for (int i = 0; i < POINTS; i++) {
    float a = -PI / 2 + i * 2 * PI / (POINTS - 1);
    p.x[i] = cx + cosf(a) * r;
    p.y[i] = cy + sinf(a) * r;
  }
  return p;
}

static float ease(float t) {
  t = fminf(1.0f, fmaxf(0.0f, t));
  return t * t * (3 - 2 * t);
}

// Draw the first `shown` of a path morphed from a to b.
static void morph(lv_layer_t* l, const Path& a, const Path& b, float m, float shown, int width,
                  uint32_t colour) {
  int last = (int)(shown * (POINTS - 1) + 0.5f);
  for (int i = 1; i <= last; i++)
    stroke(l, a.x[i - 1] + (b.x[i - 1] - a.x[i - 1]) * m, a.y[i - 1] + (b.y[i - 1] - a.y[i - 1]) * m,
           a.x[i] + (b.x[i] - a.x[i]) * m, a.y[i] + (b.y[i] - a.y[i]) * m, width, colour);
}

static uint32_t mix(uint32_t a, uint32_t b, float t) {
  int r = (a >> 16) + (((int)(b >> 16) - (int)(a >> 16)) * t);
  int g = (a >> 8 & 255) + (((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * t);
  int bl = (a & 255) + (((int)(b & 255) - (int)(a & 255)) * t);
  return (uint32_t)r << 16 | (uint32_t)g << 8 | bl;
}

void drawSplash(lv_layer_t* layer, uint32_t ms) {
  const uint32_t CREAM = 0xF5F3EE, AMBER = 0xFFA21F, NIGHT = 0x000000;
  float t = ms / 1000.0f;
  float bird = t - 0.35f;  // the finished word stays a moment before it changes

  // The word, in the middle of the screen.
  static const float wv[][2] = {{124, 104}, {134, 136}, {146, 112}, {158, 136}, {168, 104}};
  static const float lv[][2] = {{190, 76}, {190, 130}, {198, 137}};
  static const float yv[][2] = {{212, 104}, {228, 136}, {246, 104}, {228, 136}, {218, 158}, {208, 160}};
  // The bird it becomes.
  static const float beak[][2] = {{160, 101}, {168, 104}, {171, 110}, {166, 119}, {160, 130},
                                  {154, 119}, {149, 110}, {152, 104}, {160, 101}};
  static const float earL[][2] = {{112, 66}, {108, 30}, {140, 50}};
  static const float earR[][2] = {{180, 50}, {212, 30}, {208, 66}};
  static const Path wordO = ring(88, 111, 26), eyeL = ring(132, 88, 26), eyeR = ring(188, 88, 26);
  static const Path wordW = polyline(wv, 5), mouth = polyline(beak, 9);
  static const Path wordL = polyline(lv, 3), tuftL = polyline(earL, 3);
  static const Path wordY = polyline(yv, 6), tuftR = polyline(earR, 3);

  float m = ease((bird - 0.85f) / 0.65f);     // letters -> bird
  float body = ease((bird - 1.35f) / 0.35f);  // body grows behind
  float name = ease((bird - 1.75f) / 0.35f);  // the word returns underneath
  float scan = ease((bird - 1.55f) / 0.5f);   // the right half turns digital, top to bottom

  if (body > 0) {
    shape(layer, 160, 104, 138 * body, 142 * body, mix(NIGHT, 0x1D1D24, body), lroundf(62 * body));
    shape(layer, 160, 152, 62 * body, 30 * body, mix(NIGHT, 0x2A2A33, body), lroundf(15 * body));
  }

  uint32_t ink = mix(CREAM, AMBER, m);
  int width = lroundf(9 - 2 * m);
  float open = 1;  // one blink once it is a bird
  if (bird > 1.95f && bird < 2.15f) open = fabsf((bird - 2.05f) / 0.1f);
  float iris = ease((bird - 1.45f) / 0.3f);
  if (iris > 0)
    for (int side = -1; side <= 1; side += 2) {
      float x = 160 + side * 28;
      shape(layer, x, 88, 36 * iris, 36 * iris * fmaxf(0.08f, open), AMBER);
      if (open > 0.5f) {
        shape(layer, x, 88, 18 * iris, 18 * iris, 0x17171B);
        shape(layer, x + 5 * iris, 83, 7 * iris, 7 * iris, CREAM);
      }
    }
  morph(layer, wordO, eyeL, m, ease(t / 0.35f), width, mix(CREAM, CREAM, m));
  if (m > 0) morph(layer, wordO, eyeR, m, 1, width, CREAM);  // the O splits in two
  morph(layer, wordW, mouth, m, ease((t - 0.2f) / 0.3f), width, ink);
  morph(layer, wordL, tuftL, m, ease((t - 0.38f) / 0.22f), width, mix(CREAM, CREAM, m));
  morph(layer, wordY, tuftR, m, ease((t - 0.5f) / 0.3f), width, CREAM);

  if (scan > 0) {  // round dots flow into the right half, top to bottom
    for (int gx = 165; gx <= 225; gx += 9)
      for (int gy = 46; gy <= 46 + 126 * scan; gy += 9) {
        float u = (gx - 160) / 66.0f, v = (gy - 108) / 66.0f, ex = gx - 188, ey = gy - 88;
        bool strokes = gy > 98 && gy < 128 && gx < 178;  // leave the beak clear
        if (u * u + v * v <= 1 && ex * ex + ey * ey > 31 * 31 && !strokes) shape(layer, gx, gy, 6, 6, SIGNAL);
      }
  }

  if (name > 0) {  // the same split in the name: blocks, then dots
    float y = 192 + 10 * (1 - name), pitch = 5;
    float left = 160 - dotWidth("OWLY", pitch) / 2;
    dotText(layer, "OW", left, y, pitch, mix(NIGHT, CREAM, name), true);
    dotText(layer, "LY", left + 12 * pitch, y, pitch, mix(NIGHT, SIGNAL, name));
    shape(layer, 160, 233, 46 * name, 4, SIGNAL);
  }
}

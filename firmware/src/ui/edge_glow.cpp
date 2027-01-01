// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/edge_glow.h"

#include <Arduino.h>

#include "hal/panel.h"
#include "core/look/edge_light.h"
#include "hal/fx.h"

using namespace edge;

static const int SIDES = H - 2 * BAND, SPOTS = 2 * BAND * W + 2 * BAND * SIDES;
static const uint32_t FRAME_MS = 28, ON_BATTERY_MS = 8000, FADE_MS = 900;

static uint16_t *under = nullptr, *out = nullptr;  // in the panel's byte order
static Spot* spots = nullptr;
static uint16_t colours[AROUND];
static uint8_t strengths[AROUND];
static bool lit = false;

// Where a pixel of the ring is kept: the top rows, the bottom rows, then the left side and the right side.
static int place(int x, int y) {
  if (y < BAND) return y * W + x;
  if (y >= H - BAND) return (BAND + y - (H - BAND)) * W + x;
  int row = 2 * BAND * W + (x < BAND ? 0 : BAND * SIDES);
  return row + (y - BAND) * BAND + (x < BAND ? x : x - (W - BAND));
}

// Calls `each(place, pixels, count)` for every run of a block's pixels that is part of the ring.
template <class Pixel, class Each>
static void walk(Pixel* pixels, int x, int y, int w, int h, Each each) {
  for (int at = y; at < y + h; at++, pixels += w) {
    auto run = [&](int from, int to) {  // columns of the panel
      from = max(from, x), to = min(to, x + w);
      if (from < to) each(place(from, at), pixels + from - x, to - from);
    };
    if (at < BAND || at >= H - BAND) run(0, W);
    else run(0, BAND), run(W - BAND, W);
  }
}

static inline uint16_t lightOn(int at, uint16_t swapped) {
  Spot s = spots[at];
  uint32_t strength = strengths[s.around] * s.strength / FULL;
  if (!strength) return swapped;
  return __builtin_bswap16(mix(__builtin_bswap16(swapped), colours[s.around], strength));
}

void edgeGlowBegin() {
  under = (uint16_t*)ps_calloc(SPOTS, 2);
  out = (uint16_t*)ps_malloc(SPOTS * 2);
  spots = (Spot*)ps_malloc(SPOTS * sizeof(Spot));
  if (!under || !out || !spots) return (void)(spots = nullptr);  // no light, and all else as before
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++)
      if (y < BAND || y >= H - BAND || x < BAND || x >= W - BAND) spots[place(x, y)] = spot(x, y);
}

void edgeGlowUnder(const uint16_t* pixels, int x, int y, int w, int h) {
  if (spots) walk(pixels, x, y, w, h, [](int at, const uint16_t* run, int n) { memcpy(under + at, run, n * 2); });
}

void edgeGlowOver(uint16_t* pixels, int x, int y, int w, int h) {
  if (!lit) return;
  walk(pixels, x, y, w, h, [](int at, uint16_t* run, int n) {
    for (int i = 0; i < n; i++) run[i] = lightOn(at + i, run[i]);
  });
}

static void send(const uint16_t* ring) {
  auto part = [&](int x, int y, int w, int h) {
    panel::push(x, y, w, h, ring + place(x, y));
  };
  panel::wait();
  panel::open();
  part(0, 0, W, BAND);
  part(W - BAND, BAND, BAND, SIDES);
  part(0, H - BAND, W, BAND);
  part(0, BAND, BAND, SIDES);
  panel::close();
}

bool edgeGlowing() { return lit; }
void edgeGlowDrop() { lit = false; }

bool edgeGlowPoll(uint32_t now, bool allowed, bool steady) {
  static uint32_t last = 0;
  if (!spots || now - last < FRAME_MS) return false;
  last = now;

  static Ring ringNow;
  uint32_t since = 0;
  Hues hues;
  Look look = fxEdge(hues, since);
  uint32_t age = now - since;
  bool goesOn = look == Look::Work || look == Look::Ask || look == Look::Voice || look == Look::Music;
  bool over = goesOn && !steady && age >= ON_BATTERY_MS + FADE_MS;
  if (!allowed || over || !ring(look, age / 1000.0f, hues, fxSound(), ringNow)) {
    if (!lit) return false;
    lit = false;
    send(under);
    return true;
  }
  float left = goesOn && !steady && age > ON_BATTERY_MS ? 1 - (age - ON_BATTERY_MS) / (float)FADE_MS : 1;
  for (int i = 0; i < AROUND; i++) {
    uint32_t c = ringNow.colour[i];
    colours[i] = (c >> 8 & 0xF800) | (c >> 5 & 0x07E0) | (c >> 3 & 0x001F);
    strengths[i] = ringNow.strength[i] * left;
  }
  lit = true;
  for (int i = 0; i < SPOTS; i++) out[i] = lightOn(i, under[i]);
  send(out);
  return true;
}

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/edge_glow.h"

#include <M5Unified.h>

#include "core/edge_light.h"
#include "hal/fx.h"
#include "hal/recorder.h"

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

// Calls `each(place, pixel)` for every pixel of a block that is part of the ring.
template <class Pixel, class Each>
static void walk(Pixel* pixels, int x, int y, int w, int h, Each each) {
  for (int row = 0; row < h; row++) {
    int at = y + row;
    bool whole = at < BAND || at >= H - BAND;
    for (int column = 0; column < w; column++) {
      int px = x + column;
      if (!whole && px >= BAND && px < W - BAND) {
        column = W - BAND - x - 1;  // across the middle, to the other side
        continue;
      }
      each(place(px, at), pixels[row * w + column]);
    }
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
  if (spots) walk(pixels, x, y, w, h, [](int at, uint16_t pixel) { under[at] = pixel; });
}

void edgeGlowOver(uint16_t* pixels, int x, int y, int w, int h) {
  if (lit) walk(pixels, x, y, w, h, [](int at, uint16_t& pixel) { pixel = lightOn(at, pixel); });
}

static void send(const uint16_t* ring) {
  auto part = [&](int x, int y, int w, int h) {
    M5.Display.pushImage(x, y, w, h, (const lgfx::swap565_t*)(ring + place(x, y)));
  };
  M5.Display.waitDMA();
  M5.Display.startWrite();
  part(0, 0, W, BAND);
  part(W - BAND, BAND, BAND, SIDES);
  part(0, H - BAND, W, BAND);
  part(0, BAND, BAND, SIDES);
  M5.Display.endWrite();
}

bool edgeGlowing() { return lit; }
void edgeGlowDrop() { lit = false; }

bool edgeGlowPoll(uint32_t now, bool allowed, bool steady) {
  static uint32_t last = 0;
  if (!spots || now - last < FRAME_MS) return false;
  last = now;

  static Ring ringNow;
  uint32_t colour = 0, since = 0;
  Look look = fxEdge(colour, since);
  uint32_t age = now - since;
  bool goesOn = look == Look::Work || look == Look::Ask || look == Look::Voice;
  bool over = goesOn && !steady && age >= ON_BATTERY_MS + FADE_MS;
  if (!allowed || over || !ring(look, age / 1000.0f, colour, recLevel() / 255.0f, ringNow)) {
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

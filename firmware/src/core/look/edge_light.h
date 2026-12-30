// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly's light: one ring that runs round the edge of the screen and through the side lights, so that both always show the
// same moment. Where each pixel of the ring lies, and the light at each place. ui/edge_glow.cpp puts it on the panel and
// hal/fx.cpp on the side lights (core/look/lamp_light.h).
#pragma once
#include <stdint.h>

namespace edge {

const int W = 320, H = 240, BAND = 12;  // the ring lies within BAND pixels of the edge
const int DEPTH = 10, CORNER = 14;      // how far the light reaches in, and how round its corners are
const int AROUND = 256;                 // steps round the ring, clockwise from the middle of the top
const int FULL = 32;                    // the strongest light

struct Spot {
  uint8_t around, strength;  // 0..255 round the ring, and 0..FULL: strongest at the very edge
};
Spot spot(int x, int y);

// Calm is for the side lights only: awake, with nothing to say.
enum class Look : uint8_t { None, Work, Ask, Yes, No, News, Voice, Music, Calm };

// The colours light flows through: the accent, its neighbours on either side, and a pale glint. Every theme, and every song,
// has its own.
struct Hues {
  uint32_t stop[5];
};
Hues huesOf(uint32_t accent);
uint32_t flow(float at, const Hues& hues);  // at: turns, any number

struct Sound {
  float voice = 0;                         // how loud you speak, 0..1
  float bass = 0, treble = 0, loud = 0;    // the music in the room
  float pulse[5] = {-1, -1, -1, -1, -1};   // the beat, from the bottom to the top as it climbs; below 0: not heard
  float beat = 1.8f;                       // beats a second, for a groove of its own when nothing is heard
};

struct Light {
  uint32_t colour;  // 0xRRGGBB
  float strength;   // 0..1
};
// The light `at` turns round the ring, `t` seconds after the look began.
Light lightAt(Look look, float t, float at, const Hues& hues, const Sound& sound);
bool lightOver(Look look, float t);  // a look that ends by itself has

// One moment of a look: a colour and a strength (0..FULL) for every step round the ring. False once it is over.
struct Ring {
  uint32_t colour[AROUND];
  uint8_t strength[AROUND];
};
bool ring(Look look, float t, const Hues& hues, const Sound& sound, Ring& out);

// `strength` of FULL parts of `colour` over `under`, both RGB565.
inline uint16_t mix(uint16_t under, uint16_t colour, uint32_t strength) {
  const uint32_t MASK = 0x07E0F81F;  // green apart from red and blue, so one multiplication does all three
  uint32_t a = (under | (uint32_t)under << 16) & MASK, b = (colour | (uint32_t)colour << 16) & MASK;
  uint32_t c = (a * (FULL - strength) + b * strength) >> 5 & MASK;
  return (uint16_t)(c | c >> 16);
}

}  // namespace edge

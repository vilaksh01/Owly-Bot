// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// A ring of light round the edge of the screen, for the moments that matter: an agent at work, a question, yes,
// no. Where each pixel of the ring lies, and the light at each place. ui/edge_glow.cpp puts it on the panel.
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

enum class Look : uint8_t { None, Work, Ask, Yes, No, News, Voice };

// One moment of a look: a colour (0xRRGGBB) and a strength (0..FULL) for every step round the ring.
struct Ring {
  uint32_t colour[AROUND];
  uint8_t strength[AROUND];
};
// `t` is seconds since it began, `accent` the theme's colour (or an app's, for News), `voice` 0..1 how loud it is.
// Returns false once a look that ends by itself is over.
bool ring(Look look, float t, uint32_t accent, float voice, Ring& out);

// `strength` of FULL parts of `colour` over `under`, both RGB565.
inline uint16_t mix(uint16_t under, uint16_t colour, uint32_t strength) {
  const uint32_t MASK = 0x07E0F81F;  // green apart from red and blue, so one multiplication does all three
  uint32_t a = (under | (uint32_t)under << 16) & MASK, b = (colour | (uint32_t)colour << 16) & MASK;
  uint32_t c = (a * (FULL - strength) + b * strength) >> 5 & MASK;
  return (uint16_t)(c | c >> 16);
}

}  // namespace edge

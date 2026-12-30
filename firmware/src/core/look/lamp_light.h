// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The side lights as ten places on the ring of light (core/look/edge_light.h), and what an LED needs to look as smooth as a
// screen: its light is linear and has only 255 steps, of which a dim, slow pulse would use ten.
#pragma once
#include <stdint.h>

#include "core/look/edge_light.h"
#include "core/owl/owl_mind.h"

namespace lamp {

const int COUNT = 10;  // 0..4 down one bar and 5..9 up the other

struct Lamp {
  float r, g, b;  // 0..1, linear light
  Lamp(float red = 0, float green = 0, float blue = 0) : r(red), g(green), b(blue) {}
};
float place(int side, int y);                 // turns round the ring; side 0 is the left, y 0 the bottom .. 4 the top
Lamp of(uint32_t rgb, float strength);        // a screen colour as an LED shows it, strength 0..1 as the eye sees it
Lamp towards(Lamp from, Lamp to, float ms, float riseMs, float fallMs);  // eased, so nothing ever jumps
// All ten at one colour, no brighter than their supply is good for: a pure colour may be stronger than white.
Lamp torch(uint32_t rgb, float strength);
// How the owl's mood shows in the calm light: quick or slow, bright or dim, and in a colour of its own where the feeling has
// one.
struct Feeling {
  float pace, light;
  uint32_t colour;  // 0: the theme's
};
Feeling feelingOf(Mood mood);
// Whether the lights show when nothing urgent is on. glow is "Lights with screen on": 0 auto, 1 on, 2 off. saving is 0, 1 for
// the gentle battery saver or 2 for the strong one. calm: nothing is happening, so only the slow breath would show.
bool shows(bool calm, int glow, int saving, bool screenOn);
// One of four frames sent in quick turn, whose average has four times as many steps. value: 0..255
uint8_t step(float value, unsigned frame);

}  // namespace lamp

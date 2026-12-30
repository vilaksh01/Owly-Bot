// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/play/controller.h"

#include <math.h>

enum { BTN_A = 1, BTN_B = 2, BTN_X = 8, BTN_Y = 16, BTN_LB = 64, BTN_RB = 128 };
// A hand is never quite still: a small lean is no lean, or games creep.
static float steady(float v) { return fabsf(v) < 0.07f ? 0 : v; }

void padReport(const PlayState& s, PlayObject object, Flick now, uint8_t out[PAD_REPORT]) {
  uint16_t buttons = 0;
  float x = steady(s.steer), y = -steady(s.tilt), z = s.power;
  if (s.a) buttons |= BTN_A;
  if (s.b) buttons |= BTN_B;
  if (s.touch) buttons |= BTN_X;
  if (object == PlayObject::Board) {
    y = 0;
    if (now == Flick::Up) buttons |= BTN_A;
    if (now == Flick::Down) buttons |= BTN_B;
    if (now == Flick::Left) buttons |= BTN_X;
    if (now == Flick::Right) buttons |= BTN_Y;
    if (now == Flick::SpinLeft) buttons |= BTN_LB;
    if (now == Flick::SpinRight) buttons |= BTN_RB;
  } else if (object == PlayObject::Runner) {
    x = now == Flick::Left ? -1 : now == Flick::Right ? 1 : 0;
    y = now == Flick::Up ? -1 : now == Flick::Down ? 1 : 0;
  } else if (now == Flick::Hit) {
    buttons |= BTN_A;
  } else if (object == PlayObject::Plane && now != Flick::None) {
    buttons |= BTN_Y;
  }
  out[0] = (uint8_t)buttons;
  out[1] = (uint8_t)(buttons >> 8);
  out[2] = (uint8_t)(int8_t)(x * 127);
  out[3] = (uint8_t)(int8_t)(y * 127);
  out[4] = (uint8_t)(int8_t)(z * 127);
  out[5] = (uint8_t)(int8_t)(s.spin * 127);
}

PlayOutput playOutputFor(PlayObject o, bool noPad) {
  if (o == PlayObject::Mouse) return PlayOutput::Mouse;
  if (o == PlayObject::Cue || o == PlayObject::Runner) return PlayOutput::Swipe;  // games you drag on
  return noPad ? PlayOutput::Swipe : PlayOutput::Pad;
}

bool flickDrag(Flick f, int& dx, int& dy) {
  dx = f == Flick::Left ? -28 : f == Flick::Right ? 28 : 0;
  dy = f == Flick::Up || f == Flick::Hit ? -28 : f == Flick::Down ? 28 : 0;
  return dx || dy;
}

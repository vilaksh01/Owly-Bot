// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/pointer.h"

#include <math.h>

static const float DEAD = 0.10f;  // a hand at rest never drifts

int pointerSteps(float lean, float seconds, float topPerSecond, float& carry) {
  float m = fabsf(lean);
  if (m <= DEAD || seconds <= 0) {
    carry = 0;
    return 0;
  }
  float u = fminf(1.0f, (m - DEAD) / (1.0f - DEAD));
  carry += (lean < 0 ? -1 : 1) * u * u * topPerSecond * seconds;  // squared: fine control near the middle
  int whole = (int)carry;  // toward zero
  carry -= whole;
  if (whole > 127) whole = 127;  // one report holds a signed byte
  if (whole < -127) whole = -127;
  return whole;
}

int padSteps(int delta, float& carry) {
  float size = delta < 0 ? -delta : delta;
  float gain = 1.5f + (size * 0.3f < 4.5f ? size * 0.3f : 4.5f);
  float want = delta * gain + carry;
  int steps = (int)want;
  carry = want - steps;
  return steps;
}

bool padTap(int dx, int dy, unsigned long ms) { return dx >= -8 && dx <= 8 && dy >= -8 && dy <= 8 && ms < 350; }

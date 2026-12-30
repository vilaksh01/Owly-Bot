// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/play/pointer.h"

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

void PadPointer::move(int dx, int dy, uint32_t now, int& stepsX, int& stepsY) {
  static const uint32_t PAUSE = 60, USUAL = 12;            // ms: a rest starts over; about what the touch chip takes
  static const float SLOW = 60, FAST = 700;                // pixels a second; the pad is 256 wide
  static const float GENTLE = 2, SWIFT = 12;                 // steps for each pixel at those speeds
  stepsX = stepsY = 0;
  if (!dx && !dy) return;
  uint32_t gap = now - last;
  bool fresh = gap > PAUSE;
  if (fresh) gap = USUAL;
  if (gap < 4) gap = 4;
  last = now;
  float at = sqrtf((float)(dx * dx + dy * dy)) * 1000 / gap;
  speed = fresh ? at : (speed + at) / 2;  // the chip's readings are uneven
  if (fresh) carryX = carryY = 0;
  float u = fmaxf(0.0f, fminf(1.0f, (speed - SLOW) / (FAST - SLOW)));
  float gain = GENTLE + (SWIFT - GENTLE) * u;
  carryX += dx * gain;
  carryY += dy * gain;
  stepsX = (int)carryX;
  stepsY = (int)carryY;
  carryX -= stepsX;
  carryY -= stepsY;
}

bool padTap(int dx, int dy, unsigned long ms) { return dx >= -8 && dx <= 8 && dy >= -8 && dy <= 8 && ms < 350; }

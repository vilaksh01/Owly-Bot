// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Tilt to mouse movement: the same curve moves the pointer and turns the wheel.
#pragma once

#include <stdint.h>

// `lean` is -1..1 around the resting position. Returns whole steps for this tick (pixels, or wheel
// notches) and keeps the fraction in `carry`, so a slow tilt still moves, just slowly.
int pointerSteps(float lean, float seconds, float topPerSecond, float& carry);

// Touchpad movement: a slow finger is exact, a quick one crosses the screen. It goes by the finger's speed and
// not by the distance since the last look, or looking more often would make the pointer slower.
class PadPointer {
 public:
  // The finger moved this many pixels by `now` (ms). Gives pointer steps, and keeps the fractions.
  void move(int dx, int dy, uint32_t now, int& stepsX, int& stepsY);

 private:
  float speed = 0, carryX = 0, carryY = 0;  // speed in pixels a second
  uint32_t last = 0;
};

// A touch that came and went without going anywhere: a click. `dx` and `dy` are from where it came down.
bool padTap(int dx, int dy, unsigned long ms);

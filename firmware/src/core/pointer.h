// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Tilt to mouse movement: the same curve moves the pointer and turns the wheel.
#pragma once

// `lean` is -1..1 around the resting position. Returns whole steps for this tick (pixels, or wheel
// notches) and keeps the fraction in `carry`, so a slow tilt still moves, just slowly.
int pointerSteps(float lean, float seconds, float topPerSecond, float& carry);

// Touchpad movement: a slow finger is exact, a quick one crosses the screen. `delta` is what the finger moved
// since the last look; returns pointer steps and keeps the fraction in `carry`.
int padSteps(int delta, float& carry);

// A touch that came and went without going anywhere: a click. `dx` and `dy` are from where it came down.
bool padTap(int dx, int dy, unsigned long ms);

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What a person does to it: fingers on the glass, the circles below it, the power button, and moving it.
#pragma once
#include <stdint.h>

namespace input {

void update();  // reads the glass and the buttons, once for each pass of loop(). What follows is as it was then

struct Finger {
  int x, y;
  int startX, startY;  // where it came down
  uint32_t startMs;
  int movedX, movedY;  // since the update before
  bool down, pressed, released;  // is; has just been
};
int fingers();                // how many are on the glass, or have just left it
Finger finger(int which = 0);
void setSlop(int pixels);     // a finger that moves less than this is a tap

// A board without circles answers `false` here and draws keys of its own.
enum Button { LEFT, MIDDLE, RIGHT, POWER };
bool clicked(Button b);
bool held(Button b);  // has just been held for half a second
bool isDown(Button b);
bool pressed(Button b);
bool released(Button b);
bool anyCircle(bool (*is)(Button));  // anyCircle(clicked)

// False when there is no sensor, or it has nothing to say.
bool tilt(float& x, float& y, float& z, bool now = true);  // in g. Not now: a reading from a moment ago will do
bool turning(float& x, float& y, float& z);                // in degrees a second

}  // namespace input

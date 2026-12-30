// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/input.h"

#include <M5Unified.h>

namespace input {

void update() { M5.update(); }

int fingers() { return M5.Touch.getCount(); }

Finger finger(int which) {
  const auto& t = M5.Touch.getDetail(which);
  return {t.x, t.y, t.base_x, t.base_y, t.base_msec, t.deltaX(), t.deltaY(), t.isPressed(), t.wasPressed(), t.wasReleased()};
}

void setSlop(int pixels) { M5.Touch.setFlickThresh(pixels); }

static const m5::Button_Class& button(Button b) {
  return b == LEFT ? M5.BtnA : b == MIDDLE ? M5.BtnB : b == RIGHT ? M5.BtnC : M5.BtnPWR;
}
bool clicked(Button b) { return button(b).wasClicked(); }
bool held(Button b) { return button(b).wasHold(); }
bool isDown(Button b) { return button(b).isPressed(); }
bool pressed(Button b) { return button(b).wasPressed(); }
bool released(Button b) { return button(b).wasReleased(); }
bool anyCircle(bool (*is)(Button)) { return is(LEFT) || is(MIDDLE) || is(RIGHT); }

bool tilt(float& x, float& y, float& z, bool now) {
  if (now) M5.Imu.update();
  return M5.Imu.getAccel(&x, &y, &z);
}
bool turning(float& x, float& y, float& z) { return M5.Imu.getGyro(&x, &y, &z); }

}  // namespace input

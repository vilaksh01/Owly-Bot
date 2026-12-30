// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The owl's face as a screensaver: two large eyes and a beak, acting out its mood.
#pragma once
#include <Arduino.h>

#include "hal/canvas.h"
#include "ui/ui_kit.h"

struct OwlFace {
  uint32_t aimAt = 0, blinkAt = 0;
  float lookX = 0, lookY = 0, aimX = 0, aimY = 0;
};
// Paints a frame into a 320x150 canvas.
void owlFaceDraw(OwlFace& face, Canvas& canvas, uint32_t now, float dt);
OwlPose owlPose();  // the same mood on the small owl drawn on screens

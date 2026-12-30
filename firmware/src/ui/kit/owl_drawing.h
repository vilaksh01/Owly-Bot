// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The mascot, in any pose and at any size.
#pragma once
#include <lvgl.h>
#include <stdint.h>

struct OwlPose {
  float lookX = 0, lookY = 0;  // -1..1
  float open = 1;              // eyelids
  float bob = 0, flap = 0;     // pixels at k = 1
  float lean = 0;              // sideways, pixels at k = 1
  bool happy = false;          // eyes curve into a smile
  bool dizzy = false;
  bool alert = false;          // red badge
  int brow = 0;                // 1 cross, -1 sad
  int wink = 0;                // -1 the left eye, 1 the right
  bool love = false, sweat = false;
  int orbit = 0;               // 0 = none; otherwise a clock for the working dots
  int32_t carve = -1;          // the colour behind: given it, the right half breaks into pixels
  uint8_t wear = 0;            // what it has on; idlePose() gives your own owl's
};
void drawOwl(lv_layer_t* layer, float cx, float cy, float k, const OwlPose& pose);
OwlPose idlePose();  // gentle breathing, blinking and looking around

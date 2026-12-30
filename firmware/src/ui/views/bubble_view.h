// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The apps as bubbles (core/look/bubbles.h). Each icon is drawn once and kept; a frame only copies them at their sizes.
// While they move, frames go straight to the panel, as in ui/pager.h.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

struct BubbleApps {
  int count;
  uint32_t (*look)(int i);                         // changes when the icon does
  void (*draw)(lv_obj_t* on, int i, int x, int size);  // the icon, x in from both edges
  String (*name)(int i);
  void (*open)(int i);
};

void bubblesBuild(lv_obj_t* screen, const BubbleApps& apps, bool opened);  // opened: start again from the middle
// One frame, if anything moves. The two buffers hold a band of the screen each and are free between the library's own
// redraws; without them the frame goes through the library.
void bubblesPoll(uint16_t* one, uint16_t* two);
bool bubblesMoving();
void bubblesOpenMiddle();

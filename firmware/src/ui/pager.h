// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Sideways paging that follows the finger. Drawing a whole screen takes too long to do on every
// frame, so the page you are on and its neighbour are drawn once, and each frame only copies them.
#pragma once
#include <Arduino.h>

struct PagerHooks {
  bool (*touch)(int* x);          // is a finger down, and where across
  bool (*turn)(int direction);    // rebuild as the next (1) or previous (-1) page; false at either end
  void (*draw)(uint16_t* into);   // the page as it stands, 320x240 in the panel's byte order
};

// Drawing the current page ahead of a swipe halves the wait before it moves.
void pagerPrepare(const PagerHooks& hooks);
void pagerForget();  // what is on the screen changed: the prepared picture is out of date
bool pagerPrepared();

// Runs until the finger is up and the page has settled. startX is where the finger went down and
// direction which way it set off; rows top..top+height move. Returns 0 if there is no page that
// way (the touch is not used), 1 if the page changed, -1 if it sprang back.
int pagerRun(const PagerHooks& hooks, int startX, int direction, int top, int height);

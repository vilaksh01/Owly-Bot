// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/pager.h"

#include <M5Unified.h>

static const int WIDE = 320, TALL = 240;
static const int TURN_AT = 80;           // dragged this far, the page turns
static const float FLICK = 0.35f;        // pixels per millisecond: a quick flick also turns it
static const uint32_t SETTLE_MS = 180;
static uint16_t *here = nullptr, *there = nullptr;
static bool prepared = false;  // "here" already holds the page on the screen

static bool buffers() {
  if (!here) here = (uint16_t*)ps_malloc(WIDE * TALL * 2);
  if (!there) there = (uint16_t*)ps_malloc(WIDE * TALL * 2);
  return here && there;
}
void pagerPrepare(const PagerHooks& hooks) {
  if (!buffers()) return;
  hooks.draw(here);
  prepared = true;
}
void pagerForget() { prepared = false; }
bool pagerPrepared() { return prepared; }

static void frame(int offset, int direction, int top, int height) {
  M5.Display.startWrite();
  M5.Display.pushImage(offset, top, WIDE, height, (const lgfx::swap565_t*)(here + top * WIDE));
  M5.Display.pushImage(offset + direction * WIDE, top, WIDE, height, (const lgfx::swap565_t*)(there + top * WIDE));
  M5.Display.endWrite();
}

int pagerRun(const PagerHooks& hooks, int startX, int direction, int top, int height) {
  if (!buffers()) return 0;

  uint32_t began = millis();
  bool have = prepared;  // turning forgets it
  if (!hooks.turn(direction)) return 0;
  if (!have) {
    hooks.turn(-direction);
    hooks.draw(here);
    hooks.turn(direction);
  }
  hooks.draw(there);
  uint32_t ready = millis() - began, first = millis();

  // Follow the finger. offset is how far the current page has moved: against the direction.
  int offset = 0, frames = 0, x = startX;
  float speed = 0;
  uint32_t last = millis();
  while (millis() - first < 8000 && hooks.touch(&x)) {
    int to = constrain(x - startX, direction > 0 ? -WIDE : 0, direction > 0 ? 0 : WIDE);
    uint32_t now = millis();
    if (now != last) speed = 0.5f * speed + 0.5f * (to - offset) / (float)(now - last);
    offset = to, last = now;
    frame(offset, direction, top, height);
    frames++;
    feedLoopWDT();
  }
  // A finger already gone by the time the pages were drawn was a flick.
  bool turned = !frames || abs(offset) > TURN_AT || speed * -direction > FLICK;

  int from = offset, target = turned ? -direction * WIDE : 0;
  uint32_t start = millis();
  for (float p = 0; p < 1;) {
    p = min(1.0f, (millis() - start + 16) / (float)SETTLE_MS);
    float eased = 1 - (1 - p) * (1 - p) * (1 - p);
    frame(from + (int)((target - from) * eased), direction, top, height);
    frames++;
  }
  if (!turned) hooks.turn(-direction);
  Serial.printf("pager: drawn in %u ms, %d frames in %u ms, %s\n", (unsigned)ready, frames,
                (unsigned)(millis() - first), turned ? "turned" : "sprang back");
  return turned ? 1 : -1;
}

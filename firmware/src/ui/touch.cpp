// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <Arduino.h>

#include "ui/views/saver.h"
#include "hal/input.h"
#include "ui/touch.h"
#include "ui/ui.h"

static lv_indev_t* pointer = nullptr;
static bool swallow = false, onSaver = false;

static lv_point_t fakeAt, fakeFrom, fakeTo;
static uint32_t fakeUntil = 0, dragFrom = 0, dragHold = 0;
static const uint32_t DRAG_MS = 350, UNSEEN_MS = 15000;

// A pretend finger comes down when it is first looked at. Timed from the command, one that arrives at a busy moment would
// be gone before anybody saw it. If nobody looks at all, because the screen went off, it is forgotten.
static uint32_t fakeLasts = 0, fakeSentAt = 0;  // fakeLasts: still to come down, for this long

static void comeDown(int ms) {
  fakeLasts = ms;
  fakeSentAt = millis();
  fakeUntil = 0;
}
static bool fakeDown() {
  if (fakeLasts && millis() - fakeSentAt < UNSEEN_MS) return true;
  return fakeUntil && (int32_t)(fakeUntil - millis()) > 0;
}

void uiDrag(int x1, int y1, int x2, int y2, int holdMs) {  // holdMs: stay put first, as a long press
  uiWake();
  fakeFrom = {x1, y1}, fakeTo = {x2, y2};
  dragHold = holdMs;
  dragFrom = 1;
  comeDown(holdMs + DRAG_MS);
}

void uiTouch(int x, int y, int ms) {
  if (saverRunning()) onSaver = true;  // as for a finger: it ends the saver and presses nothing
  else uiWake();
  dragFrom = dragHold = 0;
  fakeAt = {x, y};
  comeDown(ms);
}

void touchRead(lv_indev_data_t* data) {
  if (fakeDown()) {
    if (fakeLasts) {
      fakeUntil = millis() + fakeLasts;
      if (dragFrom) dragFrom = millis() + dragHold;
      fakeLasts = 0;
    }
    if (dragFrom) {
      int done = constrain((int)(millis() - dragFrom), 0, (int)DRAG_MS);
      fakeAt.x = fakeFrom.x + (fakeTo.x - fakeFrom.x) * done / (int)DRAG_MS;
      fakeAt.y = fakeFrom.y + (fakeTo.y - fakeFrom.y) * done / (int)DRAG_MS;
    }
    data->point = fakeAt;
    data->state = LV_INDEV_STATE_PRESSED;
    return;
  }
  input::Finger t = input::finger();
  bool down = input::fingers() && t.y < 240;
  data->state = down && !swallow ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  if (down) {
    data->point.x = t.x;
    data->point.y = t.y;
  }
}

// What the library was last told. A tap is only handled once it has been told of the release.
static bool held = false;

static void readTouch(lv_indev_t*, lv_indev_data_t* data) {
  touchRead(data);
  held = data->state == LV_INDEV_STATE_PRESSED;
}

void touchBegin() {
  pointer = lv_indev_create();
  lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(pointer, readTouch);
  lv_indev_set_long_press_time(pointer, 500);
  lv_timer_set_period(lv_indev_get_read_timer(pointer), 10);  // touch is read more often than drawn
}

bool touchHeld() { return held; }
bool touchDown() { return input::fingers() || fakeDown(); }
void touchSwallow(bool on) { swallow = on; }
bool touchSwallowed() { return swallow; }
void touchDrop() { lv_indev_wait_release(pointer); }
bool touchOnSaver() {
  bool was = onSaver;
  onSaver = false;
  return was;
}

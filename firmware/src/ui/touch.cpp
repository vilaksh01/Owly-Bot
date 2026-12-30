// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <M5Unified.h>

#include "ui/saver.h"
#include "ui/touch.h"
#include "ui/ui.h"

static lv_indev_t* input = nullptr;
static bool swallow = false, onSaver = false;

static lv_point_t fakeAt, fakeFrom, fakeTo;
static uint32_t fakeUntil = 0, dragFrom = 0, dragHold = 0;
static const uint32_t DRAG_MS = 350;

void uiDrag(int x1, int y1, int x2, int y2, int holdMs) {  // holdMs: stay put first, as a long press
  uiWake();
  fakeFrom = {x1, y1}, fakeTo = {x2, y2};
  dragHold = holdMs;
  dragFrom = millis() + holdMs;
  fakeUntil = dragFrom + DRAG_MS;
}

void uiTouch(int x, int y, int ms) {
  if (saverRunning()) onSaver = true;  // as for a finger: it ends the saver and presses nothing
  else uiWake();
  dragFrom = dragHold = 0;
  fakeAt = {x, y};
  fakeUntil = millis() + ms;
}

void touchRead(lv_indev_data_t* data) {
  if (fakeUntil && (int32_t)(fakeUntil - millis()) > 0) {
    if (dragFrom) {
      int done = constrain((int)(millis() - dragFrom), 0, (int)DRAG_MS);
      fakeAt.x = fakeFrom.x + (fakeTo.x - fakeFrom.x) * done / (int)DRAG_MS;
      fakeAt.y = fakeFrom.y + (fakeTo.y - fakeFrom.y) * done / (int)DRAG_MS;
    }
    data->point = fakeAt;
    data->state = LV_INDEV_STATE_PRESSED;
    return;
  }
  auto t = M5.Touch.getDetail();
  bool down = M5.Touch.getCount() && t.y < 240;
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
  input = lv_indev_create();
  lv_indev_set_type(input, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(input, readTouch);
  lv_indev_set_long_press_time(input, 500);
  lv_timer_set_period(lv_indev_get_read_timer(input), 10);  // touch is read more often than drawn
}

bool touchHeld() { return held; }
bool touchDown() { return M5.Touch.getCount() || (fakeUntil && (int32_t)(fakeUntil - millis()) > 0); }
void touchSwallow(bool on) { swallow = on; }
bool touchSwallowed() { return swallow; }
void touchDrop() { lv_indev_wait_release(input); }
bool touchOnSaver() {
  bool was = onSaver;
  onSaver = false;
  return was;
}

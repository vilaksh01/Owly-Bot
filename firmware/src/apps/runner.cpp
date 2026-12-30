// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Where a card app lives: its picture below the header, and its finger and right circle.
#include <Arduino.h>
#include <lvgl.h>

#include "apps/apps.h"
#include "hal/panel.h"
#include "script/script.h"
#include "core/text/plain_text.h"
#include "core/state.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static const int TOP = 30;
static String file;
static char title[18] = "App";
static uint16_t* shown = nullptr;
static lv_obj_t *picture = nullptr, *ended = nullptr;
static bool pending = false;

static void forget(lv_event_t* e) {
  lv_obj_t** which = (lv_obj_t**)lv_event_get_user_data(e);
  if (*which == lv_event_get_target_obj(e)) *which = nullptr;
}

static void onFinger(lv_event_t* e) {
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  bool down = lv_event_get_code(e) == LV_EVENT_PRESSED || lv_event_get_code(e) == LV_EVENT_PRESSING;
  scriptTouch(constrain(p.x, 0, APP_W - 1), constrain(p.y - TOP, 0, APP_H - 1), down);
}

String appTitle(const String& appFile) {  // "space-race.lua" shows as "Space race"
  String name = appFile.substring(0, appFile.lastIndexOf('.'));
  name.replace('-', ' ');
  name.replace('_', ' ');
  if (name.length()) name.setCharAt(0, toupper(name[0]));
  return name;
}

void runnerOpen(const String& appFile) {
  file = appFile;
  strlcpy(title, appTitle(file).c_str(), sizeof(title));
  pending = true;
  if (currentPage() == APPRUN) {  // run again in place: clear what the last one left
    if (ended) lv_obj_delete(ended);
    if (shown) memset(shown, 0, APP_W * APP_H * 2);
    if (picture) lv_obj_invalidate(picture);
  }
  openPage(APPRUN);
}

static void build(lv_obj_t* scr) {
  if (!shown) shown = (uint16_t*)ps_calloc(APP_W * APP_H, 2);
  if (!shown) return;
  if (pending) memset(shown, 0, APP_W * APP_H * 2);
  picture = lv_canvas_create(scr);
  lv_canvas_set_buffer(picture, shown, APP_W, APP_H, LV_COLOR_FORMAT_RGB565_SWAPPED);
  lv_obj_set_pos(picture, 0, TOP);
  lv_obj_set_clickable(picture, true);
  lv_obj_add_event_cb(picture, forget, LV_EVENT_DELETE, &picture);
  for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
    lv_obj_add_event_cb(picture, onFinger, code, nullptr);
  ended = nullptr;
}

// Runs every pass, finger down or not (a page's tick waits while you touch).
void runnerPoll(bool screenOn) {
  bool here = currentPage() == APPRUN;
  scriptVisible(here && screenOn);
  if (!here) {
    if (scriptRunning() && scriptIsApp()) scriptStop();
    return;
  }
  if (pending) {
    if (scriptRunning() && !scriptInBackground()) return scriptStop();  // one thing runs at a time
    pending = false;
    if (!scriptRunApp(file)) toast("Could not start", file, SIGNAL);
    return;
  }
  if (!picture) return;
  if (scriptFrame(shown)) {
    // With nothing lying over it, a frame goes straight to the panel: several times quicker than
    // having the interface layer redraw it. That layer keeps the same pixels for when it must.
    if (lv_obj_get_child_count(lv_layer_top())) {
      lv_obj_invalidate(picture);
    } else {
      panel::open();
      panel::push(0, TOP, APP_W, APP_H, shown);
      panel::close();  // the SD card shares these wires
      uiPanelDrawn();
    }
  }
  if (!scriptRunning() && !ended) {  // it finished or stopped: say why
    String log = scriptLog();
    if (log.length() > 160) log = log.substring(log.length() - 160);
    ended = box(lv_obj_get_parent(picture), 12, 60, 296, 130, pal->card, 18);
    lv_obj_t* words = label(ended, plain(log, 160), &owlyFont14, pal->text, 14, 12);
    lv_obj_set_width(words, 268);
    lv_obj_add_event_cb(ended, forget, LV_EVENT_DELETE, &ended);
  }
}

static void action() { scriptPress(); }

const App runnerApp = {title, build, nullptr, action, nullptr, nullptr, false};

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The focus timer. One dial, one big number, one button.
#include <Preferences.h>
#include <time.h>

#include "apps/apps.h"
#include "apps/focus.h"
#include "hal/fx.h"
#include "services/pet_life.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

struct Week {
  uint32_t day = 0;  // days since 1970 of the newest entry
  uint16_t minutes[7] = {};  // [0] = that day, [1] = the day before...
  uint8_t sessions = 0;      // on that day
};
static Week week;
static bool loaded = false;

static uint8_t length = 25;  // minutes
static bool running = false, pauseBreak = false;  // pauseBreak: this round is a break
static uint32_t left = 25 * 60000, last = 0;
static lv_obj_t *arc, *big;
static uint32_t shownSecond = 0;

static uint32_t today() { return st.clockSet ? time(nullptr) / 86400 : week.day; }

static void load() {
  if (loaded) return;
  Preferences p;
  p.begin("owlyfocus", true);
  if (p.getBytesLength("week") == sizeof(week)) p.getBytes("week", &week, sizeof(week));
  p.end();
  loaded = true;
}

static void roll() {  // move the history up to today
  load();
  uint32_t now = today();
  if (now <= week.day) return;
  uint32_t by = now - week.day;
  for (int i = 6; i >= 0; i--) week.minutes[i] = i >= (int)by ? week.minutes[i - by] : 0;
  week.sessions = 0;
  week.day = now;
}

static void record(int minutes) {
  roll();
  week.minutes[0] += minutes;
  week.sessions++;
  Preferences p;
  p.begin("owlyfocus", false);
  p.putBytes("week", &week, sizeof(week));
  p.end();
}

bool focusRunning() { return running; }

void focusPoll() {
  uint32_t now = millis();
  if (!running) return;
  uint32_t step = now - last;
  last = now;
  left = step >= left ? 0 : left - step;
  fxProgress(1.0f - (float)left / (length * 60000.0f));
  if (left) return;
  running = false;
  if (!pauseBreak) {
    record(length);
    petEvent(PetEvent::TaskDone);
    toast("Focus done", "Nice work. Five minutes off.", SIGNAL);
  } else {
    toast("Break over", "Ready when you are.", SIGNAL);
  }
  alert(Alert::Strong, SIGNAL);
  pauseBreak = !pauseBreak;
  static uint8_t chosen = 25;
  if (pauseBreak) chosen = length, length = 5;
  else length = chosen;
  left = length * 60000;
  rebuildPage();
}

static void onToggle(lv_event_t*) {
  running = !running;
  last = millis();
  rebuildPage();
}
static void onReset(lv_event_t*) {
  running = false;
  left = length * 60000;
  rebuildPage();
}
static void onStep(lv_event_t* e) {
  int by = (int)(intptr_t)lv_event_get_user_data(e);
  length = constrain(length + by * 5, 5, 90);
  left = length * 60000;
  rebuildPage();
}

static void face() {
  uint32_t seconds = (left + 999) / 1000;
  if (seconds == shownSecond) return;
  shownSecond = seconds;
  lv_label_set_text_fmt(big, "%02u:%02u", (unsigned)(seconds / 60), (unsigned)(seconds % 60));
  lv_arc_set_value(arc, 1000 - (int)((uint64_t)left * 1000 / (length * 60000)));
}

static void round_(lv_obj_t* scr, int x, int y, int size, const char* symbol, uint32_t fill, uint32_t ink,
                   lv_event_cb_t tapped, intptr_t data = 0) {
  lv_obj_t* b = box(scr, x, y, size, size, fill, size / 2);
  lv_obj_center(label(b, symbol, &owlyFont20, ink, 0, 0));
  lv_obj_set_ext_click_area(b, 6);
  pressable(b, tapped, data);
}

static void build(lv_obj_t* scr) {
  roll();
  arc = lv_arc_create(scr);
  lv_obj_set_size(arc, 168, 168);
  lv_obj_set_pos(arc, 76, 32);
  lv_arc_set_bg_angles(arc, 135, 45);
  lv_arc_set_range(arc, 0, 1000);
  lv_obj_remove_style(arc, nullptr, LV_PART_KNOB);
  lv_obj_set_clickable(arc, false);
  lv_obj_set_style_arc_width(arc, 10, LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, 10, LV_PART_INDICATOR);
  lv_obj_set_style_arc_color(arc, hex(pal->raised), LV_PART_MAIN);
  lv_obj_set_style_arc_color(arc, hex(pauseBreak ? pal->ok : SIGNAL), LV_PART_INDICATOR);
  big = label(scr, "", &lv_font_montserrat_48, pal->text, 0, 0);
  lv_obj_align(big, LV_ALIGN_TOP_MID, 0, 82);
  lv_obj_align(label(scr, pauseBreak ? "BREAK" : "FOCUS", &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0,
               140);
  shownSecond = 0;
  face();
  if (!running) {
    round_(scr, 16, 92, 48, LV_SYMBOL_MINUS, pal->card, pal->text, onStep, -1);
    round_(scr, 256, 92, 48, LV_SYMBOL_PLUS, pal->card, pal->text, onStep, 1);
  }
  round_(scr, 132, 176, 56, running ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, SIGNAL, 0xFFFFFF, onToggle);
  if (running || left < length * 60000u) round_(scr, 74, 184, 42, LV_SYMBOL_REFRESH, pal->card, pal->text, onReset);

  // the tracker: today on the right of the button, the last seven days on the left
  label(scr, String(week.sessions) + " today", &owlyFont14, pal->text, 212, 188);
  label(scr, String(week.minutes[0]) + " min", &owlyFont12, pal->dim, 212, 207);
  if (!running && left == length * 60000u) {
    int most = 25;
    for (int m : week.minutes) most = max(most, m);
    for (int i = 0; i < 7; i++) {
      int m = week.minutes[6 - i], h = 4 + m * 32 / most;
      box(scr, 18 + i * 13, 224 - h, 8, h, i == 6 ? SIGNAL : pal->raised, 3);
    }
  }
}

static void tick(uint32_t) {
  if (running) face();
}
static void action() { onToggle(nullptr); }

const App focusApp = {"Focus", build, tick, action, nullptr, nullptr, false};

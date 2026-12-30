// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Clock: alarms, timers and a stopwatch. The focus timer is an app of its own.
#include <time.h>

#include "services/alarms.h"
#include "apps/apps.h"
#include "ui/fonts.h"
#include "core/text/clock_text.h"
#include "core/settings.h"
#include "core/state.h"
#include "ui/ui_kit.h"

enum Tab : uint8_t { ALARMS, TIMERS, STOPWATCH };
static int tab = ALARMS;
static int editing = -1;   // which alarm, -1 = the list
static Alarm draft;
static bool adding = false;  // the draft is not saved yet
static bool choosing = false;  // picking a length for a new timer
static bool custom = false;    // ...of your own
static uint8_t own[3] = {0, 20, 0};  // hours, minutes, seconds
static lv_obj_t* ownDigits[3];

static lv_obj_t *draftHour, *draftMinute, *watchFace;
static struct {
  lv_obj_t *time, *bar;
  int timer;
} faces[MAX_TIMERS];
static int faceCount = 0;

static String two(int v) { return (v < 10 ? "0" : "") + String(v); }

static String timeText(uint32_t ms) {  // for timers: whole seconds, rounded up
  uint32_t s = (ms + 999) / 1000;
  if (s >= 3600) return String(s / 3600) + ":" + two(s / 60 % 60) + ":" + two(s % 60);
  return two(s / 60) + ":" + two(s % 60);
}

static String watchText(uint32_t ms) {
  uint32_t s = ms / 1000;
  String out = two(s / 60 % 60) + ":" + two(s % 60) + "." + two(ms / 10 % 100);
  return s >= 3600 ? String(s / 3600) + ":" + out : out;
}

// A round or pill-shaped key with a generous touch area.
static lv_obj_t* key(lv_obj_t* parent, const char* text, int x, int y, int w, int h, uint32_t fill, uint32_t ink,
                     lv_event_cb_t tapped, intptr_t data = 0) {
  lv_obj_t* b = button(parent, text, x, y, w, h, fill, ink);
  lv_obj_set_ext_click_area(b, 4);
  pressable(b, tapped, data);
  return b;
}

// ---------------------------------------------------------------- alarms
static void startAdding(int) {
  adding = true;
  editing = MAX_ALARMS;
  draft = Alarm();
  if (st.clockSet) {  // the next whole hour is a likelier start than any fixed time
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    draft.hour = (t.tm_hour + 1) % 24;
  }
  rebuildPage();
}
static void onAdd(lv_event_t*) { startAdding(0); }

static void onOpenAlarm(lv_event_t* e) {
  editing = (int)(intptr_t)lv_event_get_user_data(e);
  draft = alarmAt(editing);
  adding = false;
  rebuildPage();
}

static void onSwitch(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  Alarm a = alarmAt(i);
  a.on = lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED);
  alarmSet(i, a);
}

static lv_obj_t* draftHalf;  // the AM/PM key, on the 12-hour clock

static void showDraft() {
  int hour = !cfg.hour12 ? draft.hour : draft.hour % 12 ? draft.hour % 12 : 12;
  lv_label_set_text(draftHour, cfg.hour12 ? String(hour).c_str() : two(hour).c_str());
  lv_label_set_text(draftMinute, two(draft.minute).c_str());
  if (draftHalf) lv_label_set_text(lv_obj_get_child(draftHalf, 0), amPm(draft.hour));
}

static void onHalf(lv_event_t*) {
  draft.hour = (draft.hour + 12) % 24;
  showDraft();
}

// Tap for one step, hold to run.
static void onStep(lv_event_t* e) {
  int step = (int)(intptr_t)lv_event_get_user_data(e);
  // On the 12-hour clock the hour goes round within its half; the AM/PM key changes halves.
  if (abs(step) == 100 && cfg.hour12)
    draft.hour = draft.hour / 12 * 12 + (draft.hour % 12 + (step > 0 ? 1 : 11)) % 12;
  else if (abs(step) == 100) draft.hour = (draft.hour + (step > 0 ? 1 : 23)) % 24;
  else draft.minute = (draft.minute + (step > 0 ? 1 : 59)) % 60;
  showDraft();
}

static void stepper(lv_obj_t* scr, int x, int y, const char* symbol, int step) {
  lv_obj_t* b = box(scr, x, y, 96, 38, pal->card, 19);
  lv_obj_center(label(b, symbol, &owlyFont20, pal->text, 0, 0));
  lv_obj_set_clickable(b, true);
  lv_obj_set_style_bg_color(b, hex(pal->raised), LV_STATE_PRESSED);
  lv_obj_add_event_cb(b, onStep, LV_EVENT_SHORT_CLICKED, (void*)(intptr_t)step);
  lv_obj_add_event_cb(b, onStep, LV_EVENT_LONG_PRESSED_REPEAT, (void*)(intptr_t)step);
}

static const uint8_t REPEATS[] = {0, 0x7F, 0x3E, 0x41};

static void onRepeat(lv_event_t* e) {
  draft.days = REPEATS[(intptr_t)lv_event_get_user_data(e)];
  rebuildPage();
}

static void onSave(lv_event_t*) {
  draft.on = true;
  if (adding) alarmAdd(draft);
  else alarmSet(editing, draft);
  editing = -1;
  rebuildPage();
}

static void onDelete(lv_event_t*) {
  if (!adding) alarmRemove(editing);
  editing = -1;
  rebuildPage();
}

// A figure centred over its stepper.
static lv_obj_t* digits(lv_obj_t* scr, int x) {
  lv_obj_t* l = label(scr, "", &lv_font_montserrat_48, pal->text, x, 74);
  lv_obj_set_width(l, 96);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  return l;
}

static void editor(lv_obj_t* scr) {
  int left = cfg.hour12 ? 8 : 48, right = cfg.hour12 ? 122 : 176;  // room for AM/PM beside them
  stepper(scr, left, 34, LV_SYMBOL_UP, 100);
  stepper(scr, right, 34, LV_SYMBOL_UP, 1);
  draftHour = digits(scr, left);
  label(scr, ":", &lv_font_montserrat_48, SIGNAL, (left + 96 + right) / 2 - 6, 72);
  draftMinute = digits(scr, right);
  draftHalf = nullptr;
  if (cfg.hour12) {
    draftHalf = key(scr, "AM", 234, 74, 78, 52, pal->raised, pal->text, onHalf);
    lv_obj_set_style_text_font(lv_obj_get_child(draftHalf, 0), &owlyFont20, 0);
  }
  showDraft();
  stepper(scr, left, 128, LV_SYMBOL_DOWN, -100);
  stepper(scr, right, 128, LV_SYMBOL_DOWN, -1);
  static const char* const names[] = {"Once", "Daily", "Weekdays", "Weekend"};
  static const int16_t at[] = {8, 65, 122, 221}, wide[] = {54, 54, 96, 90};  // to fit their words
  for (int i = 0; i < 4; i++) {
    bool on = draft.days == REPEATS[i];
    key(scr, names[i], at[i], 170, wide[i], 26, on ? pal->text : pal->card, on ? pal->bg : pal->dim, onRepeat, i);
  }
  if (adding) key(scr, "Cancel", 8, 200, 148, 32, pal->card, pal->text, onDelete);
  else confirmButton(scr, "Delete", "Tap again", 8, 200, 148, 32, onDelete);
  key(scr, "Save", 164, 200, 148, 32, SIGNAL, PAPER, onSave);
}

static void alarmList(lv_obj_t* scr) {
  int n = alarmCount();
  if (!n) {
    iconTile(scr, 128, 42, 64, pal->raised, Icon::Clock);
    lv_obj_align(label(scr, "No alarms", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 116);
    key(scr, "Add alarm", 60, 150, 200, 44, SIGNAL, PAPER, onAdd);
    return;
  }
  lv_obj_t* list = makeList(scr, 32, 166);
  for (int i = 0; i < n; i++) {
    Alarm a = alarmAt(i);
    lv_obj_t* c = card(list, 60);
    lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
    pressable(c, onOpenAlarm, i);
    lv_obj_t* time_ = label(c, timeDigits(a.hour, a.minute), &lv_font_montserrat_32, a.on ? pal->text : pal->dim, 14, 12);
    lv_obj_update_layout(time_);
    int after = 14 + lv_obj_get_width(time_) + 6;
    label(c, amPm(a.hour), &owlyFont14, a.on ? pal->text : pal->dim, after, 25);
    label(c, alarmRepeat(a.days), &owlyFont12, pal->dim, after + (cfg.hour12 ? 32 : 4), 26, 226 - after - 32);
    lv_obj_t* s = lv_switch_create(c);
    lv_obj_set_size(s, 54, 30);
    lv_obj_set_pos(s, 238, 15);
    lv_obj_set_ext_click_area(s, 10);
    lv_obj_set_style_bg_color(s, hex(SIGNAL), (uint32_t)LV_PART_INDICATOR | (uint32_t)LV_STATE_CHECKED);
    if (a.on) lv_obj_add_state(s, LV_STATE_CHECKED);
    lv_obj_add_event_cb(s, onSwitch, LV_EVENT_VALUE_CHANGED, (void*)(intptr_t)i);
  }
  if (n < MAX_ALARMS) key(list, "Add alarm", 0, 0, 304, 42, pal->card, pal->accent, onAdd);
}

// ---------------------------------------------------------------- timers
static const uint16_t LENGTHS[] = {1, 3, 5, 10, 15, 25, 45};  // minutes; the eighth key is your own

static void onLength(lv_event_t* e) {
  timerStart(LENGTHS[(intptr_t)lv_event_get_user_data(e)] * 60);
  choosing = false;
  rebuildPage();
}
static void onMore(lv_event_t*) {
  choosing = true;
  rebuildPage();
}
static void onToggleTimer(lv_event_t* e) {
  timerToggle((int)(intptr_t)lv_event_get_user_data(e));
  rebuildPage();
}
static void onPlusMinute(lv_event_t* e) {
  timerAdd((int)(intptr_t)lv_event_get_user_data(e), 60);
  rebuildPage();
}
static void onDropTimer(lv_event_t* e) {
  timerRemove((int)(intptr_t)lv_event_get_user_data(e));
  rebuildPage();
}

static void onCustom(lv_event_t*) {
  custom = true;
  rebuildPage();
}

static void showOwn() {
  for (int i = 0; i < 3; i++) lv_label_set_text(ownDigits[i], two(own[i]).c_str());
}

static void onOwnStep(lv_event_t* e) {
  int code = (int)(intptr_t)lv_event_get_user_data(e), i = code >> 1, top = i == 0 ? 24 : 60;
  own[i] = (own[i] + (code & 1 ? top - 1 : 1)) % top;
  showOwn();
}

static void onOwnStart(lv_event_t*) {
  uint32_t seconds = own[0] * 3600 + own[1] * 60 + own[2];
  if (!seconds) return;
  timerStart(seconds);
  custom = choosing = false;
  rebuildPage();
}
static void onOwnCancel(lv_event_t*) {
  custom = false;
  rebuildPage();
}

// Any length: hours, minutes and seconds, each with its own pair of keys.
static void ownLength(lv_obj_t* scr) {
  static const char* const names[] = {"hours", "min", "sec"};
  for (int i = 0; i < 3; i++) {
    int x = 10 + i * 102;
    for (int down = 0; down < 2; down++) {
      lv_obj_t* b = box(scr, x, down ? 126 : 34, 96, 38, pal->card, 19);
      lv_obj_center(label(b, down ? LV_SYMBOL_DOWN : LV_SYMBOL_UP, &owlyFont20, pal->text, 0, 0));
      lv_obj_set_clickable(b, true);
      lv_obj_set_style_bg_color(b, hex(pal->raised), LV_STATE_PRESSED);
      lv_obj_add_event_cb(b, onOwnStep, LV_EVENT_SHORT_CLICKED, (void*)(intptr_t)(i * 2 + down));
      lv_obj_add_event_cb(b, onOwnStep, LV_EVENT_LONG_PRESSED_REPEAT, (void*)(intptr_t)(i * 2 + down));
    }
    ownDigits[i] = label(scr, "", &lv_font_montserrat_48, pal->text, x, 72);
    lv_obj_set_width(ownDigits[i], 96);
    lv_obj_set_style_text_align(ownDigits[i], LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_t* unit = label(scr, names[i], &owlyFont12, pal->dim, x, 170);
    lv_obj_set_width(unit, 96);
    lv_obj_set_style_text_align(unit, LV_TEXT_ALIGN_CENTER, 0);
  }
  showOwn();
  key(scr, "Cancel", 8, BOTTOM - KEY_H, 148, KEY_H, pal->card, pal->text, onOwnCancel);
  key(scr, "Start", 164, BOTTOM - KEY_H, 148, KEY_H, SIGNAL, PAPER, onOwnStart);
}

static void lengths(lv_obj_t* scr) {
  lv_obj_t* mine = box(scr, 8 + 3 * 77, 36 + 82, 73, 76, pal->card, 18);
  lv_obj_set_style_bg_color(mine, hex(pal->raised), LV_STATE_PRESSED);
  lv_obj_align(label(mine, LV_SYMBOL_EDIT, &owlyFont20, SIGNAL, 0, 0), LV_ALIGN_TOP_MID, 0, 18);
  lv_obj_align(label(mine, "custom", &owlyFont12, pal->dim, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -10);
  pressable(mine, onCustom);
  for (int i = 0; i < 7; i++) {
    lv_obj_t* b = box(scr, 8 + (i % 4) * 77, 36 + (i / 4) * 82, 73, 76, pal->card, 18);
    lv_obj_set_style_bg_color(b, hex(pal->raised), LV_STATE_PRESSED);
    lv_obj_align(label(b, String(LENGTHS[i]), &lv_font_montserrat_32, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 12);
    lv_obj_align(label(b, "min", &owlyFont12, pal->dim, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -10);
    pressable(b, onLength, i);
  }
}

static void timerList(lv_obj_t* scr) {
  int active = timersActive();
  if (!active || (choosing && active < MAX_TIMERS)) return lengths(scr);
  lv_obj_t* list = makeList(scr, 32, 166);
  for (int i = 0; i < MAX_TIMERS; i++) {
    Countdown t = timerAt(i);
    if (!t.used) continue;
    lv_obj_t* c = card(list, 76);
    lv_obj_t* left = label(c, timeText(timerLeft(i)), &lv_font_montserrat_32, t.running ? pal->text : pal->dim, 14, 10);
    key(c, t.running ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, 152, 10, 46, 40, SIGNAL, PAPER, onToggleTimer, i);
    key(c, "+1", 204, 10, 46, 40, pal->raised, pal->text, onPlusMinute, i);
    key(c, LV_SYMBOL_CLOSE, 256, 10, 40, 40, pal->raised, pal->dim, onDropTimer, i);
    box(c, 14, 62, 276, 6, pal->raised, 3);
    lv_obj_t* bar = box(c, 14, 62, max<int>(6, (uint64_t)timerLeft(i) * 276 / t.total), 6, SIGNAL, 3);
    if (faceCount < MAX_TIMERS) faces[faceCount++] = {left, bar, i};
  }
  if (active < MAX_TIMERS) key(list, "New timer", 0, 0, 304, 42, pal->card, pal->accent, onMore);
}

// ---------------------------------------------------------------- stopwatch
static void onWatchToggle(lv_event_t*) {
  stopwatchToggle();
  rebuildPage();
}
static void onWatchLap(lv_event_t*) {
  stopwatchLapOrReset();
  rebuildPage();
}

static void stopwatchView(lv_obj_t* scr) {
  const Stopwatch& w = stopwatch();
  watchFace = label(scr, watchText(stopwatchTime()), &lv_font_montserrat_48, pal->text, 0, 0);
  lv_obj_align(watchFace, LV_ALIGN_TOP_MID, 0, w.lapCount ? 34 : 56);
  int y = w.lapCount ? 92 : 126;
  key(scr, w.running ? "Lap" : "Reset", 24, y, 130, 46, pal->card, w.running || w.kept ? pal->text : pal->dim,
      onWatchLap);
  key(scr, w.running ? "Stop" : "Start", 166, y, 130, 46, w.running ? pal->text : SIGNAL, w.running ? pal->bg : PAPER,
      onWatchToggle);
  if (!w.lapCount) return;
  lv_obj_t* list = makeList(scr, 144, 54);
  lv_obj_set_style_pad_row(list, 2, 0);
  for (int i = w.lapCount - 1; i >= 0; i--) {
    lv_obj_t* row = box(list, 0, 0, 304, 24, pal->bg, 0);
    label(row, "Lap " + String(i + 1), &owlyFont14, pal->dim, 16, 4);
    uint32_t lap = w.laps[i] - (i ? w.laps[i - 1] : 0);
    lv_obj_align(label(row, watchText(lap), &owlyFont14, pal->text, 0, 0), LV_ALIGN_TOP_RIGHT, -16, 4);
  }
}

// ---------------------------------------------------------------- the screen
static void onTab(lv_event_t* e) {
  int wanted = (int)(intptr_t)lv_event_get_user_data(e);
  tab = wanted;
  choosing = false;
  rebuildPage();
}

static void build(lv_obj_t* scr) {
  faceCount = 0;
  watchFace = nullptr;
  if (tab == ALARMS && editing >= 0) return editor(scr);
  if (tab == TIMERS && custom) return ownLength(scr);
  if (tab == TIMERS) timerList(scr);
  else if (tab == STOPWATCH) stopwatchView(scr);
  else alarmList(scr);
  static const char* const names[] = {"Alarm", "Timer", "Watch"};
  bottomTabs(scr, names, 3, tab, onTab);
}

static void tick(uint32_t now) {
  static uint32_t last = 0;
  static int active = -1;
  if (tab == STOPWATCH && watchFace && stopwatch().running && now - last >= 40) {
    last = now;
    lv_label_set_text(watchFace, watchText(stopwatchTime()).c_str());
  }
  if (tab != TIMERS) return;
  if (active != timersActive()) {  // one rang or was added elsewhere
    active = timersActive();
    rebuildPage();
    return;
  }
  if (now - last < 200) return;
  last = now;
  for (int i = 0; i < faceCount; i++) {
    Countdown t = timerAt(faces[i].timer);
    if (!t.used) continue;
    String text = timeText(timerLeft(faces[i].timer));
    if (text == lv_label_get_text(faces[i].time)) continue;
    lv_label_set_text(faces[i].time, text.c_str());
    lv_obj_set_width(faces[i].bar, max<int>(6, (uint64_t)timerLeft(faces[i].timer) * 276 / t.total));
  }
}

static void action() {  // the right circle: whatever the tab is mostly for
  if (tab == ALARMS && editing < 0 && alarmCount() < MAX_ALARMS) return startAdding(0);
  if (tab == TIMERS) choosing = !choosing;
  if (tab == STOPWATCH) stopwatchToggle();
  rebuildPage();
}

static bool back() {
  if (custom) {
    custom = false;
    return true;
  }
  if (editing >= 0) {
    editing = -1;
    return true;
  }
  if (tab == TIMERS && choosing && timersActive()) {
    choosing = false;
    return true;
  }
  return false;
}

static void enter() {
  editing = -1;
  choosing = custom = false;
  if (timersActive()) tab = TIMERS;  // what you most likely came to see
  else if (stopwatch().running) tab = STOPWATCH;
}

const App clockApp = {"Clock", build, tick, action, back, enter, false};

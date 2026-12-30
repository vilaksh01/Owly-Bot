// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "apps/settings_time.h"
#include "hal/clock.h"

#include <time.h>

#include "apps/apps.h"
#include "core/text/clock_text.h"
#include "core/settings.h"
#include "core/state.h"
#include "net/net.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"
#include "core/lang.h"

namespace {

constexpr long QUARTER = 15 * 60, WEST = -12 * 3600L, EAST = 14 * 3600L;

enum Part { DAY, MONTH, YEAR, HOUR, MINUTE, PARTS };
int draft[PARTS];
lv_obj_t* shown[PARTS];
void (*finished)() = nullptr;

String zoneText() {
  if (!netZoneKnown()) return T("Not set");
  long minutes = netZone() / 60, size = labs(minutes);
  char text[24];
  snprintf(text, sizeof(text), "UTC%c%ld:%02ld", minutes < 0 ? '-' : '+', size / 60, size % 60);
  return text;
}

void onZone(lv_event_t* e) {
  long step = (long)(intptr_t)lv_event_get_user_data(e) * QUARTER;
  long zone = netZoneKnown() ? netZone() + step : 0;  // the first tap starts from UTC
  netSetZone(constrain(zone, WEST, EAST));
  rebuildPage();
}

void onClockStyle() {  // saved, and the page redrawn
  settingsSave();
  rebuildPage();
}

int daysIn(int month, int year) {  // month from 0
  static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
  return month == 1 && leap ? 29 : days[month];
}

String partText(int part) {
  int v = draft[part];
  if (part == MONTH) return monthShort(v, cfg.lang);
  if (part == HOUR && cfg.hour12) return String(v % 12 ? v % 12 : 12) + (v < 12 ? " AM" : " PM");
  if (part == HOUR || part == MINUTE) return (v < 10 ? "0" : "") + String(v);
  return String(v);
}

void showDraft() {
  draft[DAY] = min(draft[DAY], daysIn(draft[MONTH], draft[YEAR]));
  for (int i = 0; i < PARTS; i++) lv_label_set_text(shown[i], partText(i).c_str());
}

// Tap for one step, hold to run. The data is the part, plus PARTS when going down.
void onStep(lv_event_t* e) {
  int data = (int)(intptr_t)lv_event_get_user_data(e);
  int part = data % PARTS, by = data < PARTS ? 1 : -1;
  const int low[] = {1, 0, 2025, 0, 0};
  int high[] = {daysIn(draft[MONTH], draft[YEAR]), 11, 2099, 23, 59};
  int span = high[part] - low[part] + 1;
  draft[part] = low[part] + (draft[part] - low[part] + by + span) % span;
  showDraft();
}

void onSave(lv_event_t*) {
  setClock(draft[YEAR], draft[MONTH] + 1, draft[DAY], draft[HOUR], draft[MINUTE], 0);
  st.clockFresh = true;  // typed by a person: Wi-Fi may learn the time zone from it
  if (finished) finished();
  rebuildPage();
}

void startDraft() {
  if (st.clockSet) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    draft[DAY] = t.tm_mday, draft[MONTH] = t.tm_mon, draft[YEAR] = t.tm_year + 1900;
    draft[HOUR] = t.tm_hour, draft[MINUTE] = t.tm_min;
  } else {
    draft[DAY] = 1, draft[MONTH] = 0, draft[YEAR] = 2027, draft[HOUR] = 12, draft[MINUTE] = 0;
  }
}

void stepKey(lv_obj_t* parent, int x, int y, const char* symbol, int data) {
  lv_obj_t* b = box(parent, x, y, 56, 34, pal->raised, 10);
  lv_obj_center(label(b, symbol, &owlyFont16, pal->text, 0, 0));
  lv_obj_set_clickable(b, true);
  lv_obj_set_style_bg_color(b, hex(pal->dim), LV_STATE_PRESSED);
  lv_obj_add_event_cb(b, onStep, LV_EVENT_SHORT_CLICKED, (void*)(intptr_t)data);
  lv_obj_add_event_cb(b, onStep, LV_EVENT_LONG_PRESSED_REPEAT, (void*)(intptr_t)data);
}

}  // namespace

String timeSettingsSummary() {
  return st.clockSet ? timeNow() + ", " + zoneText() : String("Not set");
}

void timeSettings(lv_obj_t* list) {
  static uint8_t hours;
  static const char* const styles[] = {"12 h", "24 h", ""};
  hours = cfg.hour12 ? 0 : 1;
  segmentRow(list, "Time format", &hours, styles, [] {
    cfg.hour12 = hours == 0;
    onClockStyle();
  });

  static bool automatic;
  automatic = !cfg.manualTime;
  toggleRow(list, "Set automatically", &automatic, [] {
    cfg.manualTime = !automatic;
    if (automatic) netAskTime();
    onClockStyle();
  });
  if (cfg.manualTime) {
    navRow(list, Icon::Clock, pal->raised, "Set date and time", st.clockSet ? timeNow() : String("Not set"),
           [](lv_event_t*) { settingsOpenClock(); });
    return;
  }

  lv_obj_t* c = card(list, 84);
  label(c, "Time zone", &owlyFont14, pal->text, 12, 8);
  lv_obj_align(label(c, zoneText(), &owlyFont14, pal->accent, 0, 0), LV_ALIGN_TOP_RIGHT, -12, 8);
  static const char* const steps[] = {"-1 h", "-15 m", "+15 m", "+1 h"};
  static const int quarters[] = {-4, -1, 1, 4};
  for (int i = 0; i < 4; i++)
    pressable(button(c, steps[i], 8 + i * 73, 36, 69, 40, pal->raised, pal->text), onZone, quarters[i]);
}

void timeByHand(lv_obj_t* list, void (*done)()) {
  finished = done;
  startDraft();
  lv_obj_t* c = card(list, 124);
  for (int i = 0; i < PARTS; i++) {
    int x = 4 + i * 60;
    stepKey(c, x, 8, LV_SYMBOL_UP, i);
    shown[i] = label(c, "", &owlyFont16, pal->text, x, 53);
    lv_obj_set_width(shown[i], 56);
    lv_obj_set_style_text_align(shown[i], LV_TEXT_ALIGN_CENTER, 0);
    stepKey(c, x, 82, LV_SYMBOL_DOWN, i + PARTS);
  }
  showDraft();
  pressable(button(list, "Save", 0, 0, 304, 42, SIGNAL, PAPER), onSave);
}

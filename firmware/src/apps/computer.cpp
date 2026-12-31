// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Your computer at a glance: the last three minutes of its processor, its memory and battery, and the plan limits closest
// to running out. Touch the top to see the next computer, and a limit to see them all.
#include "apps/apps.h"
#include "core/built_from.h"
#include "core/data/computer.h"
#include "core/state.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

namespace {

const int WIDE = 296, HALF = 145, CELL_H = 44, GAP = 6, LEFT = 12, TOP = 34;
const float FINE = 4, COARSE = 6;  // the pitch of the dots in the graph, and in the gauges
const int NEARLY_FULL = 80, NEARLY_EMPTY = 20;

uint16_t chosen = 0xFFFF;  // by touching; otherwise the one you are using

// One computer you can look at. A connected one that sends no readings counts too: its bridge is an old one.
struct Seat {
  uint16_t conn = 0xFFFF;
  const Computer* now = nullptr;  // its readings, if there are any
  String name;
};
const int MOST = MAX_DEVICES * 2;

int seats(Seat* out) {  // the ones with readings first
  int n = 0;
  for (const Computer& c : st.pcs) {
    if (!computerKnown(c, millis())) continue;
    out[n].conn = c.conn, out[n].now = &c, out[n].name = c.host;
    for (const Device& d : st.devices)
      if (d.used && d.conn == c.conn) out[n].name = d.name;
    n++;
  }
  for (const Device& d : st.devices) {
    const Computer* c = st.pcOf(d.conn);
    if (!d.used || !d.bridge || d.phone || (c && computerKnown(*c, millis()))) continue;
    out[n].conn = d.conn, out[n].name = d.name;
    n++;
  }
  return n;
}

int shownOf(const Seat* all, int count) {  // -1: there is none
  for (int i = 0; i < count; i++)
    if (all[i].conn == chosen) return i;
  for (int i = 0; i < count; i++)
    if (all[i].conn == st.target && all[i].now) return i;
  return count ? 0 : -1;
}

Seat shown() {  // with its place in the name, when there are several
  Seat all[MOST];
  const int count = seats(all), at = shownOf(all, count);
  if (at < 0) return Seat();
  if (count > 1) all[at].name += String("  ") + (at + 1) + "/" + count;
  return all[at];
}

void onNext(lv_event_t*) {
  Seat all[MOST];
  const int count = seats(all);
  if (count < 2) return;
  chosen = all[(shownOf(all, count) + 1) % count].conn;
  rebuildPage();
}
void onLimits(lv_event_t*) { agentsOpenLimits(); }

// ---- the limits: both windows of one account, or the fuller window of each of two ----
struct Limit {
  String name;
  bool week = false;
  int percent = -1;
};

int usedNow(int percent, uint32_t reset) {  // once it has started again nothing is used
  return percent >= 0 && reset && (int32_t)(millis() - reset) >= 0 ? 0 : percent;
}

Limit limitOf(const Usage& u, bool week) {
  Limit l;
  l.name = u.account.length() && u.account != "default" ? u.account : u.agent;
  if (l.name.length()) l.name[0] = toupper(l.name[0]);
  l.week = week;
  l.percent = week ? usedNow(u.d7, u.d7Reset) : usedNow(u.h5, u.h5Reset);
  return l;
}

Limit fuller(const Usage& u) {
  Limit hours = limitOf(u, false), week = limitOf(u, true);
  return week.percent > hours.percent ? week : hours;
}

int closest(Limit* out) {  // how many there are, 0 to 2
  const Usage *first = nullptr, *second = nullptr;
  for (const Usage& u : st.usage) {
    if (!u.used || !u.limitsMs || fuller(u).percent < 0) continue;  // limits read back from the card may be long over
    if (!first || fuller(u).percent > fuller(*first).percent) second = first, first = &u;
    else if (!second || fuller(u).percent > fuller(*second).percent) second = &u;
  }
  if (!first) return 0;
  if (second) {
    if (second < first) std::swap(first, second);  // each keeps its side while the figures change
    out[0] = fuller(*first), out[1] = fuller(*second);
    return 2;
  }
  int n = 0;
  for (bool week : {false, true}) {
    out[n] = limitOf(*first, week);
    n += out[n].percent >= 0;
  }
  return n;
}

// ---- a gauge: a name, a figure, and a row of dots ----
struct Gauge {
  lv_obj_t* dots = nullptr;
  Words figure;
  int count = 0;

  void make(lv_obj_t* scr, int x, int y, int w, const String& name, const char* window = nullptr) {
    lv_obj_t* cell = box(scr, x, y, w, CELL_H, pal->card, 14);
    if (window) pressable(cell, onLimits);
    label(cell, name, &owlyFont12, pal->dim, 13, 8, window ? 56 : w - 74);
    if (window) label(cell, window, &owlyFont12, pal->dim, 72, 8);
    lv_obj_t* value = label(cell, "", &owlyFont16, pal->text, w - 61, 5, 48);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_RIGHT, 0);
    figure.on(value, &owlyFont16, "");
    count = (w - 24) / COARSE;
    dots = dotField(cell, 13, 29, count, 1, COARSE);
  }
  void show(int percent, bool look) {
    if (!dots) return;
    figure.say(String(percent) + "%");
    uint8_t lit[WIDE / (int)COARSE] = {};
    memset(lit, 1, dotsLit(percent, count));
    dotFill(dots, lit, look ? pal->accent : pal->text, pal->raised);
  }
};

lv_obj_t *load, *percentage;
Words nameWords;
int graphRows = 0;
Gauge memory, battery, limits[2];

void figures(const Computer& c, const String& name) {
  uint8_t heights[LOAD_KEPT];
  for (int i = 0; i < LOAD_KEPT; i++) heights[i] = dotsLit(c.load[i], graphRows);
  dotFill(load, heights, c.hard ? pal->accent : pal->text, pal->raised);
  dotSet(percentage, String(c.now.cpu) + "%");
  nameWords.say(name);
  memory.show(c.now.memory, c.now.memory >= 90);
  battery.show(max(0, c.now.battery), c.now.battery <= NEARLY_EMPTY && !c.now.charging);
  Limit found[2];
  int n = closest(found);
  for (int i = 0; i < n; i++) limits[i].show(found[i].percent, found[i].percent >= NEARLY_FULL);
}

// Everything that decides which objects there are. The figures are changed in place.
BuiltFrom made;

// It has sent nothing in the time that three readings take, so it will not: the bridge is older than this page.
bool silent(const Seat& seat) {
  static uint16_t conn = 0xFFFF;
  static uint32_t since = 0;
  if (seat.conn != conn) conn = seat.conn, since = millis();
  return !seat.now && conn != 0xFFFF && millis() - since > 15000;
}

BuiltFrom keyOf() {
  BuiltFrom k;
  const Seat seat = shown();
  const Computer* c = seat.now;
  if (!c) return k.number(seat.conn).text(seat.name.c_str()).number(silent(seat));
  k.number(c->conn).number(c->now.battery >= 0).number(c->now.charging).number(c->hard);
  Limit found[2];
  int n = closest(found);
  for (int i = 0; i < n; i++) k.text(found[i].name.c_str()).number(found[i].week);
  return k.number(n);
}

bool update() {
  if (!(keyOf() == made)) return false;
  const Seat seat = shown();
  if (seat.now) figures(*seat.now, seat.name);
  return true;
}

void nothing(lv_obj_t* scr, const Seat& seat) {
  const bool there = seat.conn != 0xFFFF;
  lv_obj_t* all = box(scr, 0, TOP, 320, BOTTOM - TOP, pal->bg, 0);  // touch anywhere to see the next one
  lv_obj_set_style_bg_opa(all, LV_OPA_TRANSP, 0);
  if (there) pressable(all, onNext);
  iconTile(scr, 128, 52, 64, pal->raised, Icon::Computer);
  lv_obj_align(label(scr, there ? seat.name : String("No computer"), &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 128);
  const char* what = !there ? "Run the Owly bridge on your computer" : silent(seat) ? "Update the Owly bridge on it" : "No readings yet";
  lv_obj_t* detail = label(scr, what, &owlyFont12, pal->dim, 0, 0);
  lv_obj_align(detail, LV_ALIGN_TOP_MID, 0, 158);
}

void build(lv_obj_t* scr) {
  made = keyOf();
  memory = battery = limits[0] = limits[1] = Gauge();
  const Seat seat = shown();
  const Computer* c = seat.now;
  if (!c) return nothing(scr, seat);

  Limit found[2];
  int n = closest(found);
  const int low = BOTTOM - CELL_H, upper = n ? low - GAP - CELL_H : low, tall = upper - GAP - TOP;

  lv_obj_t* top = box(scr, LEFT, TOP, WIDE, tall, pal->card, 18);
  pressable(top, onNext);
  label(top, "Processor", &owlyFont12, pal->dim, 14, 9);
  lv_obj_t* name = label(top, "", &owlyFont12, pal->dim, 140, 9, 142);
  lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_RIGHT, 0);
  nameWords.on(name, &owlyFont12, "");
  graphRows = (tall - 38) / FINE;
  load = dotField(top, 139, 29, LOAD_KEPT, graphRows, FINE);
  percentage = dotLabel(top, "100%", 14, 29 + (graphRows * (int)FINE - 35) / 2, 5, c->hard ? pal->accent : pal->text);

  const bool cell = c->now.battery >= 0;
  memory.make(scr, LEFT, upper, cell ? HALF : WIDE, "Memory");
  if (cell) battery.make(scr, LEFT + WIDE - HALF, upper, HALF, c->now.charging ? "Charging" : "Battery");
  for (int i = 0; i < n; i++)
    limits[i].make(scr, i ? LEFT + WIDE - HALF : LEFT, low, n == 1 ? WIDE : HALF, found[i].name, found[i].week ? "7d" : "5h");
  figures(*c, seat.name);
}

void tick(uint32_t now) {  // a reading redraws nothing by itself: this looks for one
  static uint32_t looked = 0;
  if (now - looked < 250) return;
  looked = now;
  if (!update()) rebuildPage();
}

}  // namespace

const App computerApp = {"Computer", build, tick, nullptr, nullptr, nullptr, true, nullptr, nullptr, 0, 0, update};

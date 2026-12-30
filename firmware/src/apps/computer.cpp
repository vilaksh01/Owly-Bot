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

const Device* deviceOf(const Computer& c) {
  for (const Device& d : st.devices)
    if (d.used && d.conn == c.conn) return &d;
  return nullptr;
}

int known() {
  int n = 0;
  for (const Computer& c : st.pcs) n += computerKnown(c, millis());
  return n;
}

const Computer* shown() {
  for (uint16_t conn : {chosen, st.target}) {
    const Computer* c = st.pcOf(conn);
    if (c && computerKnown(*c, millis())) return c;
  }
  for (const Computer& c : st.pcs)
    if (computerKnown(c, millis())) return &c;
  return nullptr;
}

String nameOf(const Computer& c) {
  const Device* d = deviceOf(c);
  String name = d ? d->name : String(c.host);
  int place = 1;
  for (const Computer* other = st.pcs; other < &c; other++) place += computerKnown(*other, millis());
  return known() > 1 ? name + "  " + place + "/" + known() : name;
}

void onNext(lv_event_t*) {
  const Computer* now = shown();
  if (!now || known() < 2) return;
  int at = now - st.pcs;
  do at = (at + 1) % MAX_DEVICES;
  while (!computerKnown(st.pcs[at], millis()));
  chosen = st.pcs[at].conn;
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

void figures(const Computer& c) {
  uint8_t heights[LOAD_KEPT];
  for (int i = 0; i < LOAD_KEPT; i++) heights[i] = dotsLit(c.load[i], graphRows);
  dotFill(load, heights, c.hard ? pal->accent : pal->text, pal->raised);
  dotSet(percentage, String(c.now.cpu) + "%");
  nameWords.say(nameOf(c));
  memory.show(c.now.memory, c.now.memory >= 90);
  battery.show(max(0, c.now.battery), c.now.battery <= NEARLY_EMPTY && !c.now.charging);
  Limit found[2];
  int n = closest(found);
  for (int i = 0; i < n; i++) limits[i].show(found[i].percent, found[i].percent >= NEARLY_FULL);
}

// Everything that decides which objects there are. The figures are changed in place.
BuiltFrom made;
BuiltFrom keyOf() {
  BuiltFrom k;
  const Computer* c = shown();
  if (!c) {
    for (const Device& d : st.devices) k.number(d.used && d.bridge);
    return k;
  }
  k.number(c->conn).number(c->now.battery >= 0).number(c->now.charging).number(c->hard);
  Limit found[2];
  int n = closest(found);
  for (int i = 0; i < n; i++) k.text(found[i].name.c_str()).number(found[i].week);
  return k.number(n);
}

bool update() {
  if (!(keyOf() == made)) return false;
  if (const Computer* c = shown()) figures(*c);
  return true;
}

void nothing(lv_obj_t* scr) {
  const Device* waiting = nullptr;
  for (const Device& d : st.devices)
    if (d.used && d.bridge && !d.phone) waiting = &d;
  iconTile(scr, 128, 52, 64, pal->raised, Icon::Computer);
  lv_obj_align(label(scr, waiting ? waiting->name : String("No computer"), &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 128);
  lv_obj_t* detail = label(scr, waiting ? "No readings yet" : "Run the Owly bridge on your computer", &owlyFont12, pal->dim, 0, 0);
  lv_obj_align(detail, LV_ALIGN_TOP_MID, 0, 158);
}

void build(lv_obj_t* scr) {
  made = keyOf();
  memory = battery = limits[0] = limits[1] = Gauge();
  const Computer* c = shown();
  if (!c) return nothing(scr);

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
  figures(*c);
}

void tick(uint32_t now) {  // a reading redraws nothing by itself: this looks for one
  static uint32_t looked = 0;
  if (now - looked < 250) return;
  looked = now;
  if (!update()) rebuildPage();
}

}  // namespace

const App computerApp = {"Computer", build, tick, nullptr, nullptr, nullptr, true, nullptr, nullptr, 0, 0, update};

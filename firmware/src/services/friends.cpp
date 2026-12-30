// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/friends.h"

#include <Preferences.h>

#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "hal/fx.h"
#include "net/ble.h"
#include "ui/fonts.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

namespace {
const int NEAR_DBM = -80;                    // the same room, not the other end of the building
const int FEW_DBM = -70, HERE_DBM = -55;     // signal strength is only a rough distance
const uint32_t APART_MS = 10 * 60000;  // unheard this long, the next time is a new meeting
const uint32_t LISTED_MS = 40000, STAY_MS = 12000, FRAME_MS = 80;
const int PLACES = 6, ROWS = 3;

struct Friend {
  OwlCard card = {};
  uint32_t heardAt = 0;  // 0: a free place
  int rssi = -100;
} friends[PLACES];

lv_obj_t *layer = nullptr, *stage = nullptr, *none = nullptr;
lv_obj_t *rows[ROWS], *names[ROWS], *wheres[ROWS], *bars[ROWS];
lv_timer_t* frames = nullptr;
uint32_t openedAt = 0, spottedColour = 0;
bool scanning = false, together = false;
uint8_t waves = 0, theirWear = 0;

// One bit for each owl ever met, picked by its name and number.
uint8_t metBits[32];
bool metLoaded = false;

void loadMet() {
  if (metLoaded) return;
  metLoaded = true;
  Preferences p;
  p.begin("owlyfr", true);
  if (p.getBytesLength("met") == sizeof(metBits)) p.getBytes("met", metBits, sizeof(metBits));
  p.end();
}

void remember(const OwlCard& card) {
  loadMet();
  uint8_t bit = card.id;
  for (const char* c = card.name; *c; c++) bit = (uint8_t)(bit * 31 + *c);
  if (metBits[bit / 8] & 1 << bit % 8) return;
  metBits[bit / 8] |= 1 << bit % 8;
  Preferences p;
  p.begin("owlyfr", false);
  p.putBytes("met", metBits, sizeof(metBits));
  p.end();
}

const char* distance(int rssi) {
  return rssi > HERE_DBM ? "About 1 m away" : rssi > FEW_DBM ? "A few metres away" : "Further off";
}

void close() {
  if (frames) lv_timer_delete(frames);
  frames = nullptr;
  if (layer) lv_obj_delete_async(layer);
  layer = stage = none = nullptr;
  scanning = false;
}

void wave() {
  waves++;  // they see the count change
  fxCall(OwlCall::Love);
  if (!scanning) close();
}

void open() {
  close();
  uiWake();
  layer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(layer, true);
  openedAt = millis();
}

void keys(const char* leave, const char* go, lv_event_cb_t done) {
  lv_obj_t* no = button(layer, leave, MARGIN, BOTTOM - KEY_H, 96, KEY_H, pal->raised, pal->text);
  pressable(no, [](lv_event_t*) { close(); });
  lv_obj_t* yes = button(layer, go, MARGIN + 104, BOTTOM - KEY_H, 320 - 2 * MARGIN - 104, KEY_H, pal->accent, PAPER);
  pressable(yes, done);
}

// Their owl as they dress it, looking about for you. After a wave, yours is beside it.
void drawSpotted(lv_event_t* e) {
  lv_layer_t* l = lv_event_get_layer(e);
  float t = (millis() - openedAt) / 1000.0f;
  OwlPose theirs = idlePose();
  theirs.carve = 0x0C0C0E;
  theirs.wear = theirWear;
  if (!together) {
    if (t < 2.4f) theirs.lookX = sinf(t * 3.6f), theirs.open = 1;  // left, right, then at you
    else theirs.happy = fmodf(t, 4) < 1.2f;
  } else {
    theirs.happy = true, theirs.bob = -fabsf(sinf(t * 7)) * 4;
    OwlPose yours = idlePose();
    yours.carve = 0x0C0C0E;
    yours.happy = true, yours.bob = -fabsf(cosf(t * 7)) * 4;
    drawOwl(l, 76, 70, 1.05f, yours);
    float rise = fmodf(t, 1.4f) / 1.4f;
    for (int i = -1; i <= 1; i += 2) {
      float hx = 160 + i * 9, hy = 84 - rise * 50 + i * 6, k = 1.2f - rise * 0.6f;
      shape(l, hx - 4 * k, hy, 10 * k, 10 * k, SIGNAL);
      shape(l, hx + 4 * k, hy, 10 * k, 10 * k, SIGNAL);
      triangle(l, hx - 8.6f * k, hy + 2 * k, hx + 8.6f * k, hy + 2 * k, hx, hy + 12 * k, SIGNAL);
    }
  }
  uint32_t mine = SIGNAL;
  SIGNAL = spottedColour;
  drawOwl(l, together ? 244 : 160, 70, together ? 1.05f : 1.2f, theirs);
  SIGNAL = mine;
}

void spotted(const OwlCard& card, const char* headline, int rssi, bool both) {
  open();
  spottedColour = themeAccent(card.skin % themeCount());
  theirWear = card.wear;
  together = both;
  box(layer, 8, 6, 304, 122, 0x0C0C0E, 22);
  stage = box(layer, 0, 0, 320, 134, 0, 0);
  lv_obj_set_style_bg_opa(stage, LV_OPA_TRANSP, 0);
  lv_obj_add_event_cb(stage, drawSpotted, LV_EVENT_DRAW_MAIN_END, nullptr);
  lv_obj_align(label(layer, headline, &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 134);
  lv_obj_align(label(layer, String(card.name) + " - " + distance(rssi), &owlyFont14, pal->dim, 0, 0), LV_ALIGN_TOP_MID,
               0, 162);
  keys("Close", "Wave", [](lv_event_t*) { wave(); });
  frames = lv_timer_create(
      [](lv_timer_t*) {
        if (millis() - openedAt > STAY_MS) return close();
        lv_obj_invalidate(stage);
      },
      FRAME_MS, nullptr);
  fxCall(both ? OwlCall::Love : OwlCall::Hello);
}

// Rings going out from where you are.
void drawRadar(lv_event_t* e) {
  lv_layer_t* l = lv_event_get_layer(e);
  float t = fmodf((millis() - openedAt) / 1800.0f, 1);
  for (int i = 0; i < 3; i++) {
    float r = 10 + fmodf(t + i / 3.0f, 1) * 44;
    lv_draw_arc_dsc_t ring;
    lv_draw_arc_dsc_init(&ring);
    ring.color = hex(pal->accent);
    ring.opa = (lv_opa_t)(255 - (r - 10) * 5);
    ring.width = 2;
    ring.center = {62, 108};
    ring.radius = (uint16_t)r;
    ring.start_angle = 0, ring.end_angle = 360;
    lv_draw_arc(l, &ring);
  }
  shape(l, 56, 102, 12, 12, pal->accent, LV_RADIUS_CIRCLE);
}

void list() {
  int shown = 0;
  for (auto& f : friends) {
    if (shown >= ROWS || !f.heardAt || millis() - f.heardAt > LISTED_MS) continue;
    lv_label_set_text(names[shown], f.card.name);
    lv_obj_set_style_text_color(names[shown], hex(themeAccent(f.card.skin % themeCount())), 0);
    lv_label_set_text(wheres[shown], distance(f.rssi));
    lv_obj_clean(bars[shown]);
    signalBars(bars[shown], 0, 0, f.rssi);
    lv_obj_set_hidden(rows[shown++], false);
  }
  for (int i = shown; i < ROWS; i++) lv_obj_set_hidden(rows[i], true);
  lv_obj_set_hidden(none, shown > 0);
}

void scanScreen() {
  open();
  scanning = true;
  lv_obj_align(label(layer, "Find owls", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 8);
  if (!cfg.meet) {
    lv_obj_align(label(layer, "Meeting is off", &owlyFont16, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 80);
    lv_obj_align(label(layer, "Others nearby will see your owl's name", &owlyFont14, pal->dim, 0, 0),
                 LV_ALIGN_TOP_MID, 0, 108);
    keys("Close", "Turn on", [](lv_event_t*) {
      cfg.meet = true;
      settingsSave();
      scanScreen();
    });
    return;
  }
  stage = box(layer, 0, 40, 124, 136, 0, 0);
  lv_obj_set_style_bg_opa(stage, LV_OPA_TRANSP, 0);
  lv_obj_add_event_cb(stage, drawRadar, LV_EVENT_DRAW_MAIN_END, nullptr);
  for (int i = 0; i < ROWS; i++) {
    rows[i] = box(layer, 128, 40 + i * 48, 184, 44, pal->card, 12);
    names[i] = label(rows[i], "", &owlyFont16, pal->text, 12, 4);
    wheres[i] = label(rows[i], "", &owlyFont12, pal->dim, 12, 25);
    bars[i] = box(rows[i], 154, 16, 18, 12, 0, 0);
    lv_obj_set_style_bg_opa(bars[i], LV_OPA_TRANSP, 0);
  }
  none = label(layer, "Looking...", &owlyFont16, pal->dim, 180, 98);
  list();
  keys("Close", "Wave", [](lv_event_t*) { wave(); });
  frames = lv_timer_create(
      [](lv_timer_t*) {
        stayAwake();
        lv_obj_invalidate(stage);
        static int tick = 0;
        if (++tick % 12 == 0) list();  // once a second
      },
      FRAME_MS, nullptr);
}
}  // namespace

bool friendsShowing() { return layer != nullptr; }

void friendsForget() {
  memset(metBits, 0, sizeof(metBits));
  metLoaded = true;
  for (auto& f : friends) f = Friend();
  Preferences p;
  p.begin("owlyfr", false);
  p.remove("met");
  p.end();
}

int friendsMet() {
  loadMet();
  int n = 0;
  for (uint8_t bits : metBits)
    for (; bits; bits &= bits - 1) n++;
  return n;
}

void friendsScan() { scanScreen(); }

void friendsKey(int circle) { circle == 2 ? wave() : close(); }

void friendsHear(const OwlCard& card, int rssi) {
  if (rssi < NEAR_DBM) return;
  uint32_t now = millis() | 1;
  Friend* f = nullptr;
  Friend* oldest = &friends[0];
  for (auto& each : friends) {
    if (each.heardAt && each.card.id == card.id && !strcmp(each.card.name, card.name)) f = &each;
    if (!each.heardAt || (oldest->heardAt && now - each.heardAt > now - oldest->heardAt)) oldest = &each;
  }
  bool met = !f || now - f->heardAt > APART_MS;
  bool waved = f && f->card.wave != card.wave;
  // Not over a question or a call; it is heard again in a moment.
  if ((met || waved) && (st.ask.active || st.call.ringing)) return;
  if (!f) f = oldest;
  remember(card);
  f->rssi = met ? rssi : (f->rssi * 3 + rssi) / 4;  // one reading jumps about
  f->card = card;
  f->heardAt = now;
  if (waved) spotted(card, "Waved at you", f->rssi, true);
  else if (met && !scanning) spotted(card, "New owl spotted", f->rssi, false);
}

void friendsPoll() {
  if (cfg.meet && cfg.welcomed && (saving() < 2 || scanning)) {
    OwlCard mine = {};
    strlcpy(mine.name, petName(), sizeof(mine.name));
    mine.skin = cfg.skin;
    mine.wave = waves & 15;
    mine.id = unitId();
    mine.wear = cfg.wear;
    uint8_t air[16];
    cardWrite(mine, air);
    bleCard(air, scanning);
  } else {
    bleCard(nullptr, false);
  }
  uint8_t air[16];
  int rssi;
  OwlCard theirs;
  if (bleHeard(air, rssi) && cardRead(air, theirs)) friendsHear(theirs, rssi);
}

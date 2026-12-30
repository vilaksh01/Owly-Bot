// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/friends.h"

#include <Preferences.h>

#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "net/ble.h"

namespace {
const int NEAR_DBM = -80;              // the same room, not the other end of the building
const uint32_t APART_MS = 10 * 60000;  // unheard this long, the next time is a new meeting
const uint32_t LISTED_MS = 40000;
const int PLACES = 6;

struct Friend {
  OwlCard card = {};
  uint32_t heardAt = 0;  // 0: a free place
  int rssi = -100;
} friends[PLACES];

Meeting news;
bool toTell = false, looking = false;
uint8_t waves = 0;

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
}  // namespace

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

void friendsLook(bool on) { looking = on; }

void friendsWave() { waves++; }

bool friendsNews(Meeting& meeting) {
  if (!toTell) return false;
  toTell = false;
  meeting = news;
  return true;
}

int friendsNear(Meeting* list, int most) {
  int n = 0;
  for (auto& f : friends)
    if (n < most && f.heardAt && millis() - f.heardAt <= LISTED_MS) list[n++] = {f.card, f.rssi, false};
  return n;
}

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
  if (waved || (met && !looking)) news = {card, f->rssi, waved}, toTell = true;
}

void friendsPoll() {
  if (cfg.meet && cfg.welcomed && (saving() < 2 || looking)) {
    OwlCard mine = {};
    strlcpy(mine.name, petName(), sizeof(mine.name));
    mine.skin = cfg.skin;
    mine.wave = waves & 15;
    mine.id = unitId();
    mine.wear = cfg.wear;
    uint8_t air[16];
    cardWrite(mine, air);
    bleCard(air, looking);
  } else {
    bleCard(nullptr, false);
  }
  uint8_t air[16];
  int rssi;
  OwlCard theirs;
  if (bleHeard(air, rssi) && cardRead(air, theirs)) friendsHear(theirs, rssi);
}

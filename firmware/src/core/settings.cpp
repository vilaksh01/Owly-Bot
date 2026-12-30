// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/settings.h"

#include <Arduino.h>
#include <Preferences.h>

#include <algorithm>
#include <string>

#include "core/owl/friend_card.h"

Settings cfg;

void settingsLoad() {
  Preferences p;
  p.begin("owly", true);
  // Shorter from an older version: the rest keeps its default. Longer from a newer one, as in a backup: what is new comes last.
  std::string saved(p.getBytesLength("cfg"), 0);
  if (!saved.empty() && p.getBytes("cfg", &saved[0], saved.size()) == saved.size())
    memcpy(&cfg, saved.data(), std::min(saved.size(), sizeof(cfg)));
  p.end();
  cfg.owner[sizeof(cfg.owner) - 1] = cfg.pet[sizeof(cfg.pet) - 1] = cfg.startup[sizeof(cfg.startup) - 1] = 0;
}

uint8_t unitId() {  // from the chip's own address: the same after every restart
  uint64_t mac = ESP.getEfuseMac();
  return (uint8_t)(mac >> 32 ^ mac >> 40);
}
static char shownPet[16];  // for pictures only, never saved
void petNameShow(const char* name) { strlcpy(shownPet, name, sizeof(shownPet)); }
const char* petName() { return shownPet[0] ? shownPet : cfg.pet[0] ? cfg.pet : owlDefaultName(unitId()); }

void settingsSave() {
  Preferences p;
  p.begin("owly", false);
  p.putBytes("cfg", &cfg, sizeof(cfg));
  p.end();
}

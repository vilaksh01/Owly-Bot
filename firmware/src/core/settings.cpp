// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/settings.h"

#include <M5Unified.h>
#include <Preferences.h>
#include "core/friend_card.h"
#include "hal/power.h"

Settings cfg;

void settingsLoad() {
  Preferences p;
  p.begin("owly", true);
  size_t saved = p.getBytesLength("cfg");  // shorter from an older version: the rest keeps its default
  if (saved && saved <= sizeof(cfg)) p.getBytes("cfg", &cfg, saved);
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

int saving() {
  if (cfg.power != 1) return cfg.power >= 2 ? cfg.power - 1 : 0;
  static uint32_t checked = 0;
  static int level = 0;
  if (!checked || millis() - checked > 10000) {  // the reading is a bus transfer
    checked = millis() | 1;
    int battery = batteryPercent();
    bool charging = M5.Power.isCharging() == m5::Power_Class::is_charging;
    level = charging || battery > 30 ? 0 : battery > 12 ? 1 : 2;
  }
  return level;
}

uint8_t screenBrightness() {
  static const uint8_t steps[] = {8, 100, 170, 255};  // 8 is about the least the backlight holds, for dark rooms
  uint8_t chosen = steps[cfg.bright & 3];
  return saving() == 2 ? 40 : saving() == 1 ? min<uint8_t>(chosen, 60) : chosen;
}

uint32_t screenTimeoutMs() {
  static const uint32_t steps[] = {10000, 20000, 60000, 300000};
  return saving() == 2 ? 6000 : saving() == 1 ? 10000 : steps[cfg.sleep % 4];
}

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/saving.h"

#include <M5Unified.h>

#include "core/settings.h"
#include "hal/power.h"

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

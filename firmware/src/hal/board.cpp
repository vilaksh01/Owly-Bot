// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <Arduino.h>
#include "hal/board.h"

#include <M5Unified.h>

namespace board {

const char* unitTag() {
  static char tag[5];
  if (!tag[0]) snprintf(tag, sizeof(tag), "%04X", (unsigned)(uint16_t)(ESP.getEfuseMac() >> 32));
  return tag;
}

// Core2 v1.0 and v1.1 have different power chips: writing to the wrong one is not harmless.
void powerOff() {
  if (M5.Power.getType() == m5::Power_Class::pmic_axp2101) M5.Power.Axp2101.powerOff();
  else M5.Power.Axp192.powerOff();
}

}  // namespace board

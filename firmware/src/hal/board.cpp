// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <Arduino.h>
#include "hal/board.h"

#include <M5Unified.h>

namespace board {

void begin() {
  auto config = M5.config();
  config.serial_baudrate = 115200;
  M5.begin(config);
}

int speed() { return getCpuFrequencyMhz(); }
void setSpeed(int mhz) { setCpuFrequencyMhz(mhz); }

const char* unitTag() {
  static char tag[5];
  if (!tag[0]) snprintf(tag, sizeof(tag), "%04X", (unsigned)(uint16_t)(ESP.getEfuseMac() >> 32));
  return tag;
}

// Core2 v1.1 has a different power chip (AXP2101) at the same I2C address as the others' AXP192, so reading the wrong one
// gives nonsense, and writing to it is not harmless.
float chipTemperature() {
  if (M5.Power.getType() != m5::Power_Class::pmic_axp192) return -1;
  return M5.Power.Axp192.getInternalTemperature();
}

void powerOff() {
  if (M5.Power.getType() == m5::Power_Class::pmic_axp2101) M5.Power.Axp2101.powerOff();
  else M5.Power.Axp192.powerOff();
}

}  // namespace board

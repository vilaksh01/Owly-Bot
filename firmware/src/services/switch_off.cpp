// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/switch_off.h"

#include <Arduino.h>

#include "hal/input.h"
#include "hal/panel.h"
#include "core/settings.h"
#include "core/store.h"
#include "hal/board.h"
#include "hal/ota.h"
#include "hal/power.h"
#include "hal/recorder.h"
#include "net/ble.h"
#include "net/net.h"
#include "services/alarms.h"

void powerOffNow(bool restart) {
  if (recActive()) recStop();  // closes the file properly
  updateConfirm();  // turned off on purpose: it works
  settingsSave();
  storeFlush();
  powerRemember();
  netOff();
  bleSetOn(false);  // tell the phones, rather than leave them waiting for us
  delay(300);
  if (restart) ESP.restart();
  panel::light(0);
  panel::sleep();
  alarmsArmWake();  // the clock chip switches Owly back on for the next alarm
  board::powerOff();
  disableLoopWDT();
  delay(1500);
  do {  // still powered by the cable: act off until the button is pressed
    delay(100);
    input::update();
  } while (!input::clicked(input::POWER) && !input::held(input::POWER) && !alarmsDue());
  ESP.restart();
}

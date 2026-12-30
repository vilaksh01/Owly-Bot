// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly, a pocket companion for M5Stack Core2: phone notifications, AI agents, media remote.
// net/ talks to phone and computers, protocol.cpp reads agent messages,
// ui.cpp draws and takes touch, fx.cpp does sound, vibration and lights.
#include <Arduino.h>
#include <esp_ota_ops.h>

#include "console.h"
#include "hal/board.h"
#include "hal/card.h"
#include "hal/clock.h"
#include "hal/input.h"
#include "apps/apps.h"
#include "services/pet_life.h"
#include "services/web.h"
#include "services/alarms.h"
#include "services/sync.h"
#include "services/friends.h"
#include "services/screenshot.h"
#include "apps/welcome.h"
#include "core/text/plain_text.h"
#include "core/text/clock_text.h"
#include "core/data/lists.h"
#include "net/ble.h"
#include "services/play.h"
#include "hal/recorder.h"
#include "apps/focus.h"
#include "core/data/place.h"
#include "core/data/cards.h"
#include "core/music/music_log.h"
#include "services/listening.h"
#include "hal/fx.h"
#include "net/net.h"
#include "core/version.h"
#include "script/script.h"
#include "services/protocol.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/views/bubble_view.h"
#include "ui/emoji.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"
#include "hal/power.h"
#include "hal/volumes.h"
#include "hal/ota.h"

static const char* bootReason = "power on";

// The watchdog restarts the board when something hogs the Bluetooth core. Its printout only
// reaches a USB cable, so the name of the task that was hogging it is kept across the restart.
RTC_NOINIT_ATTR static char stuckTask[24];
extern "C" void esp_task_wdt_isr_user_handler(void) {
  strncpy(stuckTask, pcTaskGetName(xTaskGetCurrentTaskHandleForCPU(0)), sizeof(stuckTask) - 1);
  stuckTask[sizeof(stuckTask) - 1] = 0;
}

static void noteRestart() {
  switch (esp_reset_reason()) {
    case ESP_RST_PANIC: bootReason = "crash"; break;
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: bootReason = "froze and recovered"; break;
    case ESP_RST_BROWNOUT: bootReason = "power dipped"; break;
    case ESP_RST_SW: bootReason = "restart"; break;
    default: break;
  }
  // Power-on leaves this memory random, so it only counts after a watchdog restart.
  String stuck = esp_reset_reason() == ESP_RST_TASK_WDT ? String(stuckTask) : String();
  memset(stuckTask, 0, sizeof(stuckTask));
  Serial.printf("boot: %s %s\n", bootReason, stuck.c_str());
  Serial.printf("boot: slot %s, version %s\n", esp_ota_get_running_partition()->label, OWLY_VERSION);
  Serial.println(OWLY_SIGNATURE);
  Serial.println(OWLY_BUILD);
  if (!storeReady() || (esp_reset_reason() != ESP_RST_PANIC && !strstr(bootReason, "froze"))) return;
  File f = disk().open("/owly/crashes.txt", FILE_APPEND);
  if (f) f.printf("%s  %s %s\n", timeNow().c_str(), bootReason, stuck.c_str()), f.close();
}

// A newly installed version is on trial: the Arduino core would approve it before it has run
// at all, so that is left to loop(), once it has stayed up.
extern "C" bool verifyRollbackLater() { return true; }

void setup() {
  board::begin();
  // Anything over 16 bytes goes to the 8 MB of external RAM unless it asks otherwise: the
  // internal RAM is what Wi-Fi and Bluetooth need, and running out of it froze the device.
  heap_caps_malloc_extmem_enable(16);
  fontsBegin();
  plainBegin(fontsDraw);  // before any text arrives
  settingsLoad();
  weatherLoad();
  cardsLoad();
  musicLogLoad();
  fontsChoose(cfg.lang);
  uiBootSplash();  // something to look at while the rest starts, and the card is slow
  fxBegin(uiWake);
  playModeBoot();  // tidies up pairings after older versions, before any Bluetooth
  clockStart();
  alarmsBegin();
  storeBegin(CARD);
  volumesWarm();
  screenshotsBegin(uiCapture);
  listsBegin();
  noteRestart();
  powerBegin();
  uiBegin(APPS_LIST);
  emojiBegin();
  bleBegin({protocolLine, protocolDisconnected, [] { petEvent(PetEvent::Message); }});
  netBegin(WEB_PAGE);
  if (!cfg.welcomed && !bleBondCount()) welcomeShow();  // a new Owly
  scriptBegin(stayAwake);
  fxBoot();
  enableLoopWDT();  // a stuck loop restarts the device rather than leaving it frozen
  Serial.printf("%s ready\n", bleName());
}

void loop() {
  input::update();
  blePoll();
  consolePoll();
  uiPoll();
  // After the screen has read your fingers, so they go out at once.
  if (playModeActive()) playPoll(uiScreenOn() && !uiCovered());
  screenshotPoll();
  recorderPoll();
  fxPoll();
  storePoll();
  netPoll();
  scriptPoll();
  listeningPoll();
  volumesPoll();
  focusPoll();
  alarmsPoll();
  syncPoll();
  if (!playModeActive()) friendsPoll();

  static bool confirmed = false;
  if (!confirmed && millis() > 20000) confirmed = true, updateConfirm();

  static uint32_t lastExpiry = 0;
  if (millis() - lastExpiry > 2000) {
    lastExpiry = millis();
    protocolExpire();
  }
  delay(playModeActive() || bubblesMoving() ? 1 : uiScreenOn() || recActive() || playActive() ? 4 : 30);
}

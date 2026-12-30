// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Owly, a pocket companion for M5Stack Core2: phone notifications, AI agents, media remote.
// ble.cpp talks to phone and computers, protocol.cpp reads agent messages,
// ui.cpp draws and takes touch, fx.cpp does sound, vibration and lights.
#include <M5Unified.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <sys/time.h>
#include <time.h>

#include "console.h"
#include "apps/apps.h"
#include "services/pet_life.h"
#include "services/web.h"
#include "services/alarms.h"
#include "services/sync.h"
#include "services/friends.h"
#include "services/screenshot.h"
#include "apps/welcome.h"
#include "core/lists.h"
#include "net/ble.h"
#include "services/play.h"
#include "hal/recorder.h"
#include "apps/focus.h"
#include "core/place.h"
#include "core/cards.h"
#include "core/music_log.h"
#include "services/listening.h"
#include "hal/fx.h"
#include "net/net.h"
#include "core/version.h"
#include "script/script.h"
#include "services/protocol.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/bubble_view.h"
#include "ui/emoji.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"
#include "hal/power.h"
#include "hal/volumes.h"
#include "hal/ota.h"

State st;

void toast(const String& head, const String& body, uint32_t color) {
  st.toast.head = plain(head, 60);   // scrolls if long
  st.toast.body = plain(body, 120);  // two lines, then dots
  st.toast.color = color;
  st.toast.uid = 0;
  st.toast.atMs = millis() | 1;
  st.dirty = true;
}

// ---- clock ----
String timeNow() {
  if (!st.clockSet) return "";
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return timeOfDay(t.tm_hour, t.tm_min);
}

void setClockEpoch(uint32_t localEpoch) {
  struct timeval tv = {(time_t)localEpoch, 0};
  settimeofday(&tv, nullptr);
  st.clockSet = true;
  struct tm t;
  time_t s = localEpoch;
  gmtime_r(&s, &t);
  M5.Rtc.setDateTime(&t);  // survives a restart
  st.dirty = true;
}

void setClock(int year, int month, int day, int hour, int minute, int second) {
  struct tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  setClockEpoch(mktime(&t));  // TZ is unset, so this treats the fields as they are
}

static void clockFromRtc() {
  auto d = M5.Rtc.getDateTime();
  if (d.date.year < 2025) return;
  setClock(d.date.year, d.date.month, d.date.date, d.time.hours, d.time.minutes, d.time.seconds);
}

// The character that starts at `i`, and how many bytes it takes. 0 when the text stops in the middle of one.
static uint32_t characterAt(const String& in, size_t i, int& bytes) {
  uint8_t c = in[i];
  bytes = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
  if (i + bytes > in.length()) return bytes = 0;
  uint32_t cp = bytes == 1 ? c : c & (0x7F >> bytes);
  for (int k = 1; k < bytes; k++) cp = cp << 6 | ((uint8_t)in[i + k] & 0x3F);
  return cp;
}

// Typographic marks as the ones on a keyboard, or null.
static const char* plainMark(uint32_t cp) {
  switch (cp) {
    case 0x2018: case 0x2019: return "'";
    case 0x201C: case 0x201D: return "\"";
    case 0x2013: case 0x2014: return "-";
    case 0x2026: return "...";
    case '\n': case '\t': return " ";
    default: return nullptr;
  }
}

static bool drawable(uint32_t cp) {
  if (cp < 127) return cp >= 32;
  if (emojiKnown(cp)) return true;
  lv_font_glyph_dsc_t glyph;
  return cp >= 0xA0 && cp < 0x10000 && lv_font_get_glyph_dsc(&owlyFont14, &glyph, cp, 0) && !glyph.is_placeholder && glyph.box_w;
}

// Text from a phone or computer, cut to `maxLen` characters. What the fonts cannot draw (most emoji,
// direction marks, scripts that need shaping) is left out; the emoji it has pictures for stay.
String plain(const String& in, size_t maxLen) {
  String out;
  out.reserve(min((size_t)in.length(), maxLen));
  size_t shown = 0;
  for (size_t i = 0; i < in.length() && shown < maxLen;) {
    int n;
    uint32_t cp = characterAt(in, i, n);
    if (!n) break;
    if (const char* mark = plainMark(cp)) out += mark, shown++;
    else if (drawable(cp)) out += in.substring(i, i + n), shown++;
    i += n;
  }
  out.trim();
  return out.length() || !in.length() ? out : String("(emoji or other script)").substring(0, maxLen);
}

String deviceName(const String& in) {
  String name = plain(in, 40);
  int owner = name.indexOf("'s ");
  if (owner >= 0) name = name.substring(owner + 3);
  // Host names have no spaces or apostrophes: "Sams-MacBook-Pro-2".
  for (const char* kind : {"-MacBook", "-Mac-", "-iMac", "-iPad", "-iPhone"}) {
    int at = name.indexOf(kind);
    if (at >= 0) {
      name = name.substring(at + 1);
      name.replace('-', ' ');
      if (name.length() > 2 && isdigit(name[name.length() - 1]) && name[name.length() - 2] == ' ')
        name.remove(name.length() - 2);  // the "2" a second machine of the same name gets
      break;
    }
  }
  return plain(name, 16);
}

const char* bootReason = "power on";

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
  File f = SD.open("/owly/crashes.txt", FILE_APPEND);
  if (f) f.printf("%s  %s %s\n", timeNow().c_str(), bootReason, stuck.c_str()), f.close();
}

// A newly installed version is on trial: the Arduino core would approve it before it has run
// at all, so that is left to loop(), once it has stayed up.
extern "C" bool verifyRollbackLater() { return true; }

void setup() {
  auto m5cfg = M5.config();
#ifdef ARDUINO
  m5cfg.serial_baudrate = 115200;
#endif
  M5.begin(m5cfg);
  // Anything over 16 bytes goes to the 8 MB of external RAM unless it asks otherwise: the
  // internal RAM is what Wi-Fi and Bluetooth need, and running out of it froze the device.
  heap_caps_malloc_extmem_enable(16);
  fontsBegin();  // text is tidied against them, so before anything arrives
  settingsLoad();
  weatherLoad();
  cardsLoad();
  musicLogLoad();
  fontsChoose(cfg.lang);
  uiBootSplash();  // something to look at while the rest starts, and the card is slow
  fxBegin(uiWake);
  playModeBoot();  // tidies up pairings after older versions, before any Bluetooth
  clockFromRtc();
  alarmsBegin();
  storeBegin();
  volumesWarm();
  screenshotsTidy();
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
  M5.update();
  blePoll();
  consolePoll();
  uiPoll();
  if (playModeActive()) playPoll();  // after the screen has read your fingers, so they go out at once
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

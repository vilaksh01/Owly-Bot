// SPDX-License-Identifier: Apache-2.0
// Owly, a pocket companion for M5Stack Core2: phone notifications, AI agents, media remote.
// ble.cpp talks to phone and computers, protocol.cpp reads agent messages,
// ui.cpp draws and takes touch, fx.cpp does sound, vibration and lights.
#include <M5Unified.h>
#include <SD.h>
#include <SPI.h>
#include <esp_ota_ops.h>
#include <sys/time.h>
#include <time.h>

#include "apps/apps.h"
#include "services/alarms.h"
#include "services/sync.h"
#include "services/friends.h"
#include "core/pet_rules.h"
#include "apps/welcome.h"
#include "core/lists.h"
#include "net/ble.h"
#include "services/play.h"
#include "hal/recorder.h"
#include "apps/focus.h"
#include "hal/fx.h"
#include "core/media.h"
#include "net/net.h"
#include "core/version.h"
#include "script/script.h"
#include "services/protocol.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "services/owl.h"
#include "ui/saver.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"
#include "hal/power.h"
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

// Text from a phone or computer, cut to `maxLen` characters. What the fonts cannot draw (emoji,
// direction marks, scripts that need shaping) is left out.
String plain(const String& in, size_t maxLen) {
  String out;
  out.reserve(min((size_t)in.length(), maxLen));
  size_t shown = 0;
  for (size_t i = 0; i < in.length() && shown < maxLen;) {
    uint8_t c = in[i];
    int n = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    if (i + n > in.length()) break;
    uint32_t cp = n == 1 ? c : c & (0x7F >> n);
    for (int k = 1; k < n; k++) cp = cp << 6 | ((uint8_t)in[i + k] & 0x3F);
    const char* simple = cp == 0x2018 || cp == 0x2019 ? "'" : cp == 0x201C || cp == 0x201D ? "\""
                         : cp == 0x2013 || cp == 0x2014 ? "-" : cp == 0x2026 ? "..." : nullptr;
    lv_font_glyph_dsc_t glyph;
    if (simple) {
      out += simple, shown++;
    } else if (cp >= 32 && cp < 127) {
      out += (char)cp, shown++;
    } else if (cp == '\n' || cp == '\t') {
      out += ' ', shown++;
    } else if (cp >= 0xA0 && cp < 0x10000 && lv_font_get_glyph_dsc(&owlyFont14, &glyph, cp, 0) &&
               !glyph.is_placeholder && glyph.box_w) {
      out += in.substring(i, i + n), shown++;
    }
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

// The same JSON lines are accepted over USB serial, for testing without Bluetooth.
static void serviceSerial() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n') {
      if (line == "?") {
        int sessions = 0, usage = 0, remotes = 0;
        for (auto& d : st.devices) remotes += d.used && d.media;
        for (auto& s : st.sessions) sessions += s.used;
        for (auto& u : st.usage) usage += u.used;
        Serial.printf("name=%s remotes=%d phone=%d pc=%d sessions=%d usage=%d ask=%d notes=%d heap=%u bat=%d\n",
                      bleName(), remotes, st.phone, st.computers, sessions, usage, st.ask.active, st.noteCount,
                      ESP.getFreeHeap(), batteryPercent());
      } else if (line == "allow" || line == "deny") {
        Serial.printf("decided %s for %s\n", line.c_str(), st.ask.id.c_str());
        protocolDecide(line == "allow");
      } else if (line == "power") {
        Serial.printf("vbus=%d mV bat=%d%% %d mV current=%d mA charging=%d\n", M5.Power.getVBUSVoltage(),
                      (int)M5.Power.getBatteryLevel(), M5.Power.getBatteryVoltage(), (int)M5.Power.getBatteryCurrent(),
                      (int)M5.Power.isCharging());
      } else if (line == "powermenu") {
        uiShowPowerMenu();
      } else if (line == "keys") {
        uiShowKeyboard();
      } else if (line == "gauge") {
        powerReport(Serial);
      } else if (line == "leds") {
        fxTest(Serial);
      } else if (line.startsWith("bustest")) {
        uiBusTest(Serial, line.length() > 8 ? line.substring(8).toInt() : 80);
      } else if (line == "bench") {
        uiBench(Serial);
      } else if (line == "splash") {
        uiShowSplash();
      } else if (line == "rec") {
        if (recActive()) recStop();
        else if (!recStart()) Serial.println(recError());
        Serial.printf("recording=%d ms=%u level=%d\n", recActive(), (unsigned)recMillis(), recLevel());
      } else if (line.startsWith("sdtest")) {  // sdtest [MHz]: 1 MB to the card
        static uint8_t block[4096];
        int mhz = line.length() > 7 ? line.substring(7).toInt() : 0;
        if (mhz) {
          SD.end();
          int cs = M5.getPin(m5::pin_name_t::sd_spi_cs);
          Serial.printf("sdtest: mount at %d MHz = %d\n", mhz, SD.begin(cs, SPI, mhz * 1000000));
        }
        File f = SD.open("/owly/sdtest.bin", FILE_WRITE);
        int ok = 0, failed = 0, first = -1;
        uint32_t worst = 0, begin = millis();
        for (int i = 0; f && i < 256 && failed < 4; i++) {
          uint32_t t = millis();
          feedLoopWDT();
          if (f.write(block, sizeof(block)) == sizeof(block)) ok++;
          else {
            failed++;
            if (first < 0) first = i;
            f.close();
            f = SD.open("/owly/sdtest.bin", FILE_APPEND);
          }
          worst = max<uint32_t>(worst, millis() - t);
        }
        f.close();
        Serial.printf("sdtest: ok=%d failed=%d first=%d slowest=%u ms total=%u ms type=%d\n", ok, failed, first,
                      (unsigned)worst, (unsigned)(millis() - begin), (int)SD.cardType());
        SD.remove("/owly/sdtest.bin");
      } else if (line == "charge") {
        uiShowCharge();
      } else if (line == "who") {
        for (auto& d : st.devices)
          if (d.used)
            Serial.printf("who: conn=%u name=%s phone=%d bridge=%d media=%d target=%d\n", d.conn, d.name.c_str(),
                          d.phone, d.bridge, d.media, d.conn == st.target);
        Serial.printf("who: playing=%d from conn=%u\n", np.playing, np.conn);
      } else if (line == "name" || line.startsWith("name ")) {  // name the computer in use; empty forgets it
        bleRename(st.target, line.substring(min((int)line.length(), 5)));
      } else if (line.startsWith("look ")) {  // look APPEARANCE COLOUR, not saved
        int theme, skin;
        if (sscanf(line.c_str() + 5, "%d %d", &theme, &skin) == 2) cfg.theme = theme, cfg.skin = skin, rebuildPage();
      } else if (line == "texts") {
        uiTexts(Serial);
      } else if (line == "mem") {
        Serial.printf("mem: internal %u free, %u largest, psram %u free\n", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL), (unsigned)ESP.getFreePsram());
      } else if (line == "panel") {
        uiShowPanel();
      } else if (line == "wifi" || line == "wifi off" || line == "wifi join" || line == "wifi info") {
        if (line == "wifi") netHotspot();
        else if (line == "wifi off") netOff();
        else if (line == "wifi join") netStation();
        Serial.printf("wifi: mode=%d name=%s address=%s pin=%s heap=%u\n", (int)netMode(), netName().c_str(),
                      netAddress().c_str(), netPin().c_str(), ESP.getFreeHeap());
      } else if (line.startsWith("call")) {  // a pretend call, to see the screen: call, call on, call off
        st.call = Call();
        if (line != "call off") {
          st.call.ringing = line == "call", st.call.active = line == "call on";
          st.call.canAccept = st.call.ringing, st.call.canEnd = true;
          st.call.uid = 0xEFFFFFFF;  // no real notification has this number
          st.call.who = "Test caller", st.call.app = "Phone";
          if (st.call.active) uiShowCall();
        }
      } else if (line.startsWith("app ")) {
        runnerOpen(line.substring(4));
      } else if (line == "install") {
        updateInstall();
      } else if (line.startsWith("run ")) {
        scriptRun(line.substring(4));
      } else if (line == "log") {
        Serial.printf("script %s running=%d\n%s", scriptName().c_str(), (int)scriptRunning(), scriptLog().c_str());
      } else if (line == "devices") {
        uiShowDevices();
      } else if (line == "shot") {
        disableLoopWDT();  // sending a picture over USB takes longer than the watchdog allows
        uiScreenshot(Serial);
        enableLoopWDT();
      } else if (line == "audit") {
        uiAudit(Serial);
      } else if (line.startsWith("tap ") || line.startsWith("hold ")) {  // tap 0|1|2
        uiButton(line.substring(line.indexOf(' ') + 1).toInt(), line.startsWith("hold"));
      } else if (line == "later") {
        protocolLater();
      } else if (line.startsWith("touch ")) {  // touch X Y
        uiTouch(line.substring(6).toInt(), line.substring(line.lastIndexOf(' ') + 1).toInt());
      } else if (line.startsWith("press ")) {  // press X Y MS: a held touch
        int x, y, ms;
        if (sscanf(line.c_str() + 6, "%d %d %d", &x, &y, &ms) == 3) uiTouch(x, y, ms);
      } else if (line == "nocard") {
        storePretendNoCard();
        Serial.println("card: ignored until restart");
      } else if (line == "bonds") {
        bleBonds(Serial);
      } else if (line == "sd") {
        Serial.println(storeSummary());
      } else if (line.startsWith("drag ")) {  // drag X1 Y1 X2 Y2
        int x1, y1, x2, y2;
        if (sscanf(line.c_str() + 5, "%d %d %d %d", &x1, &y1, &x2, &y2) == 4) uiDrag(x1, y1, x2, y2);
      } else if (line.startsWith("media ")) {  // media 205 = play/pause
        bleMedia(line.substring(6).toInt());
      } else if (line == "usage clear") {  // forget every usage reading, on the card too
        for (auto& u : st.usage) u = Usage();
        storeUsageChanged();
        storeFlush();
        st.dirty = true;
      } else if (line.startsWith("timer ")) {  // timer SECONDS
        timerStart(line.substring(6).toInt());
      } else if (line.startsWith("alarm ")) {  // alarm HH MM [days]: add one
        Alarm a;
        a.hour = line.substring(6, 8).toInt() % 24;
        a.minute = line.substring(9, 11).toInt() % 60;
        a.days = line.length() > 12 ? line.substring(12).toInt() & 0x7F : 0;
        Serial.printf("alarm %d\n", alarmAdd(a));
      } else if (line == "alarms clear") {
        while (alarmCount()) alarmRemove(0);
      } else if (line == "welcome") {  // setup again, without erasing anything
        welcomeShow();
      } else if (line.startsWith("meet ")) {  // meet 0 or 1
        cfg.meet = line.substring(5).toInt();
        settingsSave();
      } else if (line == "friends forget") {  // as if no owl had ever been met
        friendsForget();
      } else if (line.startsWith("petname ")) {  // petname NAME: shown, not saved
        petNameShow(line.substring(8).c_str());
      } else if (line.startsWith("wear ")) {  // try something on the owl; not saved
        cfg.wear = line.substring(5).toInt() % WEARS;
      } else if (line.startsWith("friend ")) {  // friend NAME WAVES: as if that Owly were heard
        OwlCard card = {};
        String rest = line.substring(7);
        int space = rest.indexOf(' ');
        strlcpy(card.name, rest.substring(0, space < 0 ? rest.length() : space).c_str(), sizeof(card.name));
        card.wave = space < 0 ? 0 : rest.substring(space + 1).toInt();
        card.skin = 1;
        card.wear = WEAR_CROWN;
        friendsHear(card, -50);
      } else if (line == "demo") {  // screenshots: your own content off the screen until a restart
        bleSetOn(false);
        st.noteCount = st.unread = 0;
        for (auto& s : st.sessions) s.used = false;
        for (auto& u : st.usage) u.used = false;  // only in memory: nothing is saved over
        st.ask = Ask(), st.call = Call(), st.toast = Toast(), st.actions = Actions();
        np = NowPlaying();
        st.phone = true, st.dirty = true;
      } else if (line == "owl lift" || line == "owl shake") {  // as if it had been moved
        owlFeel(line == "owl lift" ? Moved::Lifted : Moved::Shaken);
      } else if (line.startsWith("owl ")) {  // owl N: a mood from core/owl_mind.h, for 30 s
        owlForce((Mood)line.substring(4).toInt(), 30000);
      } else if (line.startsWith("saver ")) {  // saver 1..5: start a screensaver
        uiShowSaver(line.substring(6).toInt());
      } else if (line.startsWith("wall ")) {  // wall N: choose a wallpaper, 0 = plain
        cfg.wall = line.substring(5).toInt();
        settingsSave();
        uiShowPage(currentPage());
      } else if (line.startsWith("page ")) {
        uiShowPage(line.substring(5).toInt());
      } else if (line.startsWith("skin ")) {
        cfg.skin = line.substring(5).toInt() % themeCount();  // not saved
        uiShowPage(0);
      } else if (line.startsWith("theme ")) {
        cfg.theme = line.substring(6).toInt() % 3;  // not saved
        st.dirty = true;
      } else if (line.length()) {
        protocolLine(0xFFFE, line);
      }
      line = "";
    } else if (c != '\r' && line.length() < 2000) {
      line += c;
    }
  }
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
  if (!storeReady() || (esp_reset_reason() != ESP_RST_PANIC && !strstr(bootReason, "froze"))) return;
  File f = SD.open("/owly/crashes.txt", FILE_APPEND);
  if (f) f.printf("%s  %s %s\n", timeNow().c_str(), bootReason, stuck.c_str()), f.close();
}

// A newly installed version is on trial: the Arduino core would approve it before it has run
// at all, so that is left to loop(), once it has stayed up.
extern "C" bool verifyRollbackLater() { return true; }

void setup() {
  auto m5cfg = M5.config();
  m5cfg.serial_baudrate = 115200;
  M5.begin(m5cfg);
  // Anything over 64 bytes goes to the 8 MB of external RAM unless it asks otherwise: the
  // internal RAM is what Wi-Fi and Bluetooth need, and running out of it froze the device.
  heap_caps_malloc_extmem_enable(64);
  fontsBegin();  // text is tidied against them, so before anything arrives
  settingsLoad();
  fxBegin();
  playModeBoot();  // picks the set of pairings, before any Bluetooth
  clockFromRtc();
  alarmsBegin();
  storeBegin();
  listsBegin();
  noteRestart();
  powerBegin();
  uiBegin();
  if (playModeActive()) playBegin();
  else bleBegin();
  if (!playModeActive() && !cfg.welcomed && !bleBondCount()) welcomeShow();  // a new Owly
  scriptBegin();
  fxBoot();
  enableLoopWDT();  // a stuck loop restarts the device rather than leaving it frozen
  Serial.printf("%s ready\n", bleName());
}

void loop() {
  M5.update();
  if (playModeActive()) playPoll();
  else blePoll();
  serviceSerial();
  uiPoll();
  recorderPoll();
  fxPoll();
  storePoll();
  netPoll();
  scriptPoll();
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
  delay(playModeActive() ? 1 : uiScreenOn() || recActive() || playActive() ? 4 : 30);
}

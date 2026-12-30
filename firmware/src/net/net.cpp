// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "net/net.h"
#include "hal/clock.h"
#include "hal/board.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiUdp.h>

#include "core/settings.h"
#include "core/state.h"
#include "core/look/theme.h"
#include "hal/power.h"

static const uint32_t IDLE_OFF_MS = 15 * 60000, JOIN_MS = 20000;

static NetMode mode = NetMode::Off;
static NetPage page;
static WiFiUDP ntp;
static String pin, hotName, hotKey, problem, failed;
static uint32_t lastUse = 0, joinStarted = 0, ntpAsked = 0, synced = 0;
static bool serving = false;

void netBegin(const NetPage& served) { page = served; }
void netUsed() { lastUse = millis(); }

NetMode netMode() { return mode; }
bool netOnline() { return mode == NetMode::Station && WiFi.status() == WL_CONNECTED; }
String netPin() { return pin; }
const char* netProblem() { return problem.c_str(); }
String netKey() { return hotKey; }
String netFailed() { return failed; }
static String joinedName();
String netName() { return mode == NetMode::Hotspot ? hotName : joinedName(); }
String netWebName() {  // two Owlys on one network must not share a name
  String name = String("owly-") + board::unitTag() + ".local";
  name.toLowerCase();
  return name;
}

String netAddress() {
  if (mode == NetMode::Hotspot) return WiFi.softAPIP().toString();
  return netOnline() ? WiFi.localIP().toString() : String();
}

static String saved(const char* key) {
  Preferences p;
  p.begin("owlynet", true);
  String v = p.isKey(key) ? p.getString(key, "") : String();
  p.end();
  return v;
}
static void keep(const char* key, const String& v) {
  Preferences p;
  p.begin("owlynet", false);
  p.putString(key, v);
  p.end();
}
// Remembered networks, newest first: [["name","password"], ...]
static const int KEPT = 6;
static void networks(JsonDocument& d) {
  if (deserializeJson(d, saved("nets")) || !d.is<JsonArray>()) d.to<JsonArray>();
}
static String passwordFor(const String& name) {
  JsonDocument d;
  networks(d);
  for (JsonArray n : d.as<JsonArray>())
    if (name == (n[0] | "")) return n[1] | "";
  return "";
}
String netSaved() {
  JsonDocument d;
  networks(d);
  return d[0][0] | "";
}
bool netKnown(const String& name) {
  JsonDocument d;
  networks(d);
  for (JsonArray n : d.as<JsonArray>())
    if (name == (n[0] | "")) return true;
  return false;
}
void netSave(const String& name, const String& password) {
  JsonDocument old, next;
  networks(old);
  JsonArray list = next.to<JsonArray>();
  JsonArray first = list.add<JsonArray>();
  first.add(name);
  first.add(password);
  for (JsonArray n : old.as<JsonArray>())
    if (name != (n[0] | "") && (int)list.size() < KEPT) list.add(n);
  String text;
  serializeJson(next, text);
  keep("nets", text);
}

int netKnownCount() {
  JsonDocument d;
  networks(d);
  return d.as<JsonArray>().size();
}
String netKnownName(int i) {
  JsonDocument d;
  networks(d);
  return d[i][0] | "";
}
void netForget(const String& name) {
  JsonDocument old, next;
  networks(old);
  JsonArray list = next.to<JsonArray>();
  for (JsonArray n : old.as<JsonArray>())
    if (name != (n[0] | "")) list.add(n);
  String text;
  serializeJson(next, text);
  keep("nets", text);
  if (failed == name) failed = "", problem = "";
}

void netTimezone(long offsetSeconds) {
  String minutes(offsetSeconds / 60);
  if (labs(offsetSeconds) <= 14 * 3600 && saved("tz") != minutes) keep("tz", minutes);
}

bool netZoneKnown() { return saved("tz").length(); }
void netAskTime() { synced = ntpAsked = 0; }
long netZone() { return saved("tz").toInt() * 60; }

void netSetZone(long offsetSeconds) {
  // A clock that was right in the old zone is moved to the new one, so it stays right.
  if (st.clockSet && netZoneKnown()) setClockEpoch(time(nullptr) + offsetSeconds - netZone());
  netTimezone(offsetSeconds);
  netAskTime();
}

static void serve() {
  if (serving) return;
  page.start();
  MDNS.begin(netWebName().substring(0, netWebName().length() - 6).c_str());  // without ".local"
  serving = true;
}

// ---------------------------------------------------------------- starting and stopping
static String joined;
static bool autoJoin = false;
static String joinedName() { return joined; }
static uint32_t scannedAt = 0;

static void stopServing() {
  if (serving) {
    page.stop();
    MDNS.end();
    serving = false;
  }
  ntp.stop();
}

static void fresh() {
  stopServing();
  char digits[8];
  snprintf(digits, sizeof(digits), "%06u", (unsigned)(esp_random() % 1000000));
  pin = digits;
  problem = "";
  failed = "";
  autoJoin = false;
  scannedAt = 0;
  lastUse = millis();
}

// The Wi-Fi driver crashes, rather than failing, when internal RAM runs out: check first.
static bool room() {
  if (WiFi.getMode() != WIFI_OFF) return true;  // already paid for
  size_t free_ = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
  Serial.printf("wifi: %u bytes of internal RAM free\n", (unsigned)free_);
  if (free_ >= 52000) return true;  // a hotspot takes about 42 KB, and 30 KB were left after it in every test
  problem = "Not enough memory. Restart Owly first.";
  return false;
}

void netHotspot() {
  fresh();
  mode = NetMode::Off;
  if (!room()) return;
  hotName = String("Owly-") + board::unitTag();
  hotKey = saved("hotkey");
  if (hotKey.length() < 8) {  // made once, so phones that joined keep working
    static const char letters[] = "abcdefghjkmnpqrstuvwxyz23456789";
    hotKey = "";
    for (int i = 0; i < 10; i++) hotKey += letters[esp_random() % (sizeof(letters) - 1)];
    keep("hotkey", hotKey);
  }
  WiFi.persistent(false);
  WiFi.mode(WIFI_AP);
  if (!WiFi.softAP(hotName.c_str(), hotKey.c_str())) {
    problem = "Could not start the hotspot";
    WiFi.mode(WIFI_OFF);
    return;
  }
  mode = NetMode::Hotspot;
  serve();
}

void netJoin(const String& name) {
  if (!netKnown(name)) return;
  if (mode == NetMode::Station) netOff();  // or the old link would pass for the new one
  fresh();
  mode = NetMode::Off;
  if (WiFi.getMode() == WIFI_AP) WiFi.mode(WIFI_OFF);
  if (!room()) return;
  joined = name;
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(name.c_str(), passwordFor(name).c_str());
  mode = NetMode::Station;
  joinStarted = millis();
  ntpAsked = 0;
}
void netStation() { netJoin(netSaved()); }

void netOff() {
  stopServing();
  autoJoin = false;
  scannedAt = 0;
  if (WiFi.getMode() != WIFI_OFF) {
    WiFi.disconnect(true);
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_OFF);
  }
  mode = NetMode::Off;
}

// Internet time, on joining and then every six hours. The time zone comes from a computer or the
// web page; failing that it is worked out from a clock a phone has just set.
static void askTime() {
  if (synced && millis() - synced < 6 * 3600000u) return;
  if (!ntpAsked) {
    uint8_t packet[48] = {0x1B};
    ntp.begin(2390);
    if (ntp.beginPacket("pool.ntp.org", 123)) ntp.write(packet, sizeof(packet)), ntp.endPacket();
    ntpAsked = millis() | 1;
  } else if (ntp.parsePacket() >= 48) {
    uint8_t packet[48];
    ntp.read(packet, sizeof(packet));
    uint32_t seconds = (uint32_t)packet[40] << 24 | (uint32_t)packet[41] << 16 | packet[42] << 8 | packet[43];
    if (seconds < 3900000000u) return;
    uint32_t utc = seconds - 2208988800u;
    // An iPhone's clock is right, summer time included, so the zone is learned from it.
    if (st.clockFresh && (st.phone || !saved("tz").length())) {
      long ahead = (long)time(nullptr) - (long)utc;
      netTimezone(lroundf(ahead / 900.0f) * 900);  // zones are whole quarter hours
    }
    if (saved("tz").length() && !cfg.manualTime) {
      setClockEpoch(utc + saved("tz").toInt() * 60);
      st.clockFresh = true;
    }
    synced = millis() | 1;
    ntpAsked = 0;
  } else if (millis() - ntpAsked > 10000) {
    ntpAsked = 0;
  }
}

void netScan(bool keepProblem) {
  if (mode != NetMode::Off) netOff();
  if (!keepProblem) problem = "", failed = "";
  if (!room()) return;
  WiFi.persistent(false);
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  WiFi.scanDelete();
  WiFi.scanNetworks(true);
  scannedAt = millis() | 1;
}
void netAuto() {
  netScan();
  autoJoin = scannedAt != 0;
}
int netScanCount() { return max(-1, (int)WiFi.scanComplete()); }
String netScanName(int i) { return WiFi.SSID(i); }
bool netScanLocked(int i) { return WiFi.encryptionType(i) != WIFI_AUTH_OPEN; }

void netDoneLooking() {
  if (mode == NetMode::Off && scannedAt) netOff(), autoJoin = false;
}

void netPoll() {
  if (autoJoin && netScanCount() >= 0) {
    autoJoin = false;
    for (int i = 0; i < netScanCount(); i++)  // results come strongest first
      if (netKnown(netScanName(i))) {
        netJoin(netScanName(i));
        st.rebuild = true;
        return;
      }
    netOff();
    netScan(true);
    problem = "No saved network is in range";
    toast("Wi-Fi", problem, SIGNAL);
    st.rebuild = true;
  }
  if (mode == NetMode::Off) {  // do not leave the radio on after only looking around
    if (scannedAt && millis() - scannedAt > 90000) netOff();
    return;
  }
  if (mode == NetMode::Station) {
    if (netOnline()) {
      if (!serving) Serial.printf("wifi: joined, address %s\n", WiFi.localIP().toString().c_str()), serve(), st.rebuild = true;
      askTime();
    } else if (!serving && millis() - joinStarted > JOIN_MS) {
      Serial.printf("wifi: join failed, status %d\n", (int)WiFi.status());
      netOff();
      problem = "Could not join. Password changed?";
      failed = joined;
      st.rebuild = true;
      return;
    }
  }
  if (serving) {
    disableLoopWDT();  // sending a large file takes longer than the watchdog allows
    page.poll();
    enableLoopWDT();
  }
  if (millis() - lastUse > IDLE_OFF_MS && !cableIn()) {
    netOff();
    toast("Wi-Fi", "Turned off after 15 quiet minutes", SIGNAL);
    st.rebuild = true;
  }
}

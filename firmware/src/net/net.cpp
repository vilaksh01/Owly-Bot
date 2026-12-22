// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "net/net.h"
#include "hal/board.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <M5Unified.h>
#include <Preferences.h>
#include <SD.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <esp_task_wdt.h>

#include "apps/apps.h"
#include "hal/fx.h"
#include "script/script.h"
#include "core/place.h"
#include "core/cards.h"
#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/ota.h"
#include "net/ble.h"
#include "ui/ui_kit.h"
#include "core/version.h"
#include "net/web_page.h"
#include "net/bridge_files.h"
#include "hal/power.h"

static const uint32_t IDLE_OFF_MS = 15 * 60000, JOIN_MS = 20000;

static NetMode mode = NetMode::Off;
static WebServer* server = nullptr;
static WiFiUDP ntp;
static String pin, hotName, hotKey, problem, failed;
static uint32_t lastUse = 0, joinStarted = 0, ntpAsked = 0, synced = 0;
static bool serving = false;
static int wrong = 0;
static uint32_t lockedUntil = 0;
static String guessed[4];  // the latest wrong PINs: saying one again is not a new guess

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

// ---------------------------------------------------------------- the page's requests
static void refuse(int code, const char* why) { server->send(code, "text/plain", why); }

static bool allowed() {
  lastUse = millis();
  if ((int32_t)(lockedUntil - millis()) > 0) {
    refuse(429, "Too many wrong PINs. Wait a minute.");
    return false;
  }
  String given = server->header("X-Pin");
  if (!given.length()) given = server->arg("pin");
  if (given == pin) {
    wrong = 0;
    return true;
  }
  bool again = false;  // a page left open from last time repeats its old PIN every few seconds
  for (const String& g : guessed) again |= g == given;
  if (given.length() && !again) {
    guessed[wrong % 4] = given;
    if (++wrong >= 5) lockedUntil = millis() + 60000, wrong = 0;
  }
  refuse(403, "Wrong PIN. It is shown on the device.");
  return false;
}

static bool card() {
  if (storeReady()) return true;
  refuse(503, "No SD card in the device.");
  return false;
}

static bool cleanPath(const String& p) { return p.startsWith("/") && p.indexOf("..") < 0 && p.length() < 200; }
static bool cleanName(const String& n) {
  return n.length() && n.length() < 64 && n.indexOf('/') < 0 && n.indexOf('\\') < 0 && n != "." && n != "..";
}
static void ok() { server->send(200, "text/plain", "ok"); }
static void json(JsonDocument& d) {
  String out;
  serializeJson(d, out);
  server->send(200, "application/json", out);
}

static void onStatus() {
  uint32_t used = lastUse;
  if (!allowed()) return;
  lastUse = used;  // the page asks every few seconds: an open tab must not keep Wi-Fi on
  JsonDocument d;
  int links = 0;
  bool bridge = false;
  for (auto& x : st.devices) {
    links += x.used;
    bridge |= x.used && x.bridge;
  }
  d["battery"] = batteryPercent();
  d["links"] = links;
  d["bridge"] = bridge;
  d["card"] = storeReady();
  d["version"] = OWLY_VERSION;
  d["author"] = OWLY_AUTHOR;
  char accent[8];  // so the page wears the same colour as the device
  snprintf(accent, sizeof(accent), "#%06X", (unsigned)(SIGNAL & 0xFFFFFF));
  d["accent"] = accent;
  d["look"] = paperTheme() ? "paper" : darkTheme() ? "dark" : "light";
  d["mood"] = st.mood;
  d["name"] = bleName();
  d["place"] = weatherPlace().set ? weatherPlace().name : "";
  if (weatherPlace().set) {
    d["lat"] = weatherPlace().lat;
    d["lon"] = weatherPlace().lon;
  }
  json(d);
}

static void onTime() {
  if (!allowed()) return;
  uint32_t t = strtoul(server->arg("t").c_str(), nullptr, 10);
  int off = server->arg("off").toInt();
  if (t > 1700000000 && abs(off) <= 14 * 60) {
    keep("tz", String(off));
    if (!cfg.manualTime) setClockEpoch(t + off * 60);
    st.clockFresh = true;
  }
  ok();
}

static void onShot() {  // a picture of the screen onto the card: the page then shows it, from Pictures/Screenshots
  if (!allowed() || !card()) return;
  st.shotAt = (millis() + 300) | 1;
  ok();
}

static void onPlace() {  // from the page's search; "off=1" forgets it
  if (!allowed()) return;
  if (server->arg("off") == "1") {
    weatherForget();
    ok();
  } else if (weatherSetPlace(server->arg("name").c_str(), server->arg("lat").toFloat(), server->arg("lon").toFloat())) {
    ok();
  } else {
    server->send(400, "text/plain", "Not a place");
  }
}

static void onWeather() {  // a reading the open page looked up, in the units of core/weather.h
  if (!allowed()) return;
  Weather w;
  w.valid = true;
  w.tenths = constrain(server->arg("t").toInt(), -900, 700);
  w.code = constrain(server->arg("code").toInt(), 0, 99);
  w.day = server->arg("day") != "0";
  w.high = constrain(server->arg("hi").toInt(), -90, 70), w.low = constrain(server->arg("lo").toInt(), -90, 70);
  w.rain = constrain(server->arg("rain").toInt(), 0, 100), w.wind = constrain(server->arg("wind").toInt(), 0, 255);
  if (weatherPlace().set) weatherSet(w);
  ok();
}

static void onCards() {  // every card, and the choices for editing them
  if (!allowed()) return;
  JsonDocument d;
  JsonArray list = d["cards"].to<JsonArray>();
  for (int i = 0; i < cardCount(); i++) {
    const Card& c = cardAt(i);
    JsonObject o = list.add<JsonObject>();
    o["kind"] = (int)c.kind, o["layout"] = c.layout, o["design"] = c.design, o["look"] = c.look, o["deco"] = c.deco;
    o["size"] = c.size, o["order"] = c.order;
    o["title"] = c.title, o["name"] = c.name, o["role"] = c.role, o["org"] = c.org;
    o["phone"] = c.phone, o["email"] = c.email, o["url"] = c.url, o["note"] = c.note;
    o["fits"] = cardFits(cardPayload(c, CardLive()));
  }
  for (int k = 0; k < (int)CardKind::COUNT; k++) d["kinds"].add(cardKindName((CardKind)k));
  for (int h = 0; h < HUES; h++) d["hues"].add(cardLookName(h * 2));
  for (int x = 0; x < DECOS; x++) d["decos"].add(cardDecoName(x));
  for (int l = 0; l < LAYOUTS; l++) d["layouts"].add(cardLayoutName(l));
  for (int z = 0; z < SIZES; z++) d["sizes"].add(cardSizeName(z));
  for (int k = 0; k < (int)CardKind::COUNT; k++) {
    JsonArray names = d["designs"].add<JsonArray>();
    for (int n = 0; n < cardDesigns((CardKind)k); n++) names.add(cardDesignName((CardKind)k, n));
  }
  for (int t = 0; t < cardTemplates(); t++) {
    JsonObject o = d["templates"].add<JsonObject>();
    const CardTemplate& tpl = cardTemplate(t);
    o["name"] = String(cardDesignName(tpl.kind, tpl.design)) + " - " + cardLookName(tpl.look) + ", " + cardToneName(tpl.look);
    o["group"] = cardGroupName(tpl.group);
  }
  String out;
  serializeJson(d, out);
  server->send(200, "application/json", out);
}

static void onCard() {  // one card: change it, add it (i = the next free place) or del=1
  if (!allowed()) return;
  int i = server->arg("i").toInt();
  if (i < 0 || i > cardCount() || i >= MAX_CARDS) return refuse(400, "No such card");
  if (server->arg("del") == "1") {
    cardRemove(i);
    return ok();
  }
  Card c = i < cardCount() ? cardAt(i) : server->hasArg("template") ? cardFromTemplate(server->arg("template").toInt()) : Card();
  auto text = [&](const char* name, char* into, size_t size) {
    if (server->hasArg(name)) strlcpy(into, plain(server->arg(name), size - 1).c_str(), size);
  };
  if (server->hasArg("kind")) c.kind = (CardKind)constrain(server->arg("kind").toInt(), 0, (int)CardKind::COUNT - 1);
  if (server->hasArg("layout")) c.layout = constrain(server->arg("layout").toInt(), 0, LAYOUTS - 1);
  if (server->hasArg("design")) c.design = constrain(server->arg("design").toInt(), 0, cardDesigns(c.kind) - 1);
  if (server->hasArg("look")) c.look = constrain(server->arg("look").toInt(), 0, LOOKS - 1);
  if (server->hasArg("deco")) c.deco = constrain(server->arg("deco").toInt(), 0, DECOS - 1);
  if (server->hasArg("size")) c.size = constrain(server->arg("size").toInt(), 0, SIZES - 1);
  if (server->hasArg("order")) c.order = server->arg("order").toInt() ? 1 : 0;
  text("title", c.title, sizeof(c.title)), text("name", c.name, sizeof(c.name)), text("role", c.role, sizeof(c.role));
  text("org", c.org, sizeof(c.org)), text("phone", c.phone, sizeof(c.phone)), text("email", c.email, sizeof(c.email));
  text("url", c.url, sizeof(c.url)), text("note", c.note, sizeof(c.note));
  if (!cardSet(i, c)) return refuse(400, "Eight is the most");
  ok();
}

static void onMessage() {
  if (!allowed()) return;
  String title = server->arg("title").substring(0, 60), body = server->arg("body").substring(0, 160);
  addEvent("Web", title, body, SIGNAL);
  st.unread++;
  toast(plain(title, 40), plain(body, 160), SIGNAL);
  alert(Alert::Normal);
  ok();
}

struct Field {
  const char* key;
  const char* label;
  const char* options;  // separated by |
  uint8_t* value;
};
static Field FIELDS[] = {
    {"skin", "Theme", nullptr, &cfg.skin},
    {"theme", "Appearance", "Auto|Dark|Light", &cfg.theme},
    {"bright", "Brightness", "1|2|3|4", &cfg.bright},
    {"sleep", "Screen timeout", "10 s|20 s|1 min|5 min", &cfg.sleep},
    {"sound", "Volume", "Off|Low|Medium|High", &cfg.sound},
    {"buzz", "Vibration", "Off|Low|High", &cfg.buzz},
    {"lights", "Side lights", "Off|Low|High", &cfg.lights},
    {"glow", "Lights with screen on", "Auto|On|Off", &cfg.glow},
    {"power", "Battery saver", "Full|Auto|Saver|Maximum", &cfg.power},
    {"quiet", "Do Not Disturb", "Off|On", (uint8_t*)&cfg.quiet},
    {"hide", "Hide previews", "Off|On", (uint8_t*)&cfg.hide},
};

static int options(const Field& f, JsonArray out) {
  if (!f.options) {
    for (int i = 0; i < themeCount(); i++) out.add(themeName(i));
    return themeCount();
  }
  String all = f.options;
  int from = 0, n = 0;
  while (from <= (int)all.length()) {
    int bar = all.indexOf('|', from);
    if (bar < 0) bar = all.length();
    out.add(all.substring(from, bar));
    from = bar + 1;
    n++;
  }
  return n;
}

static void onSettings() {
  if (!allowed()) return;
  if (server->method() == HTTP_POST) {
    for (auto& f : FIELDS) {
      if (!server->hasArg(f.key)) continue;
      JsonDocument d;
      int n = options(f, d.to<JsonArray>()), v = server->arg(f.key).toInt();
      if (v >= 0 && v < n) *f.value = v;
    }
    settingsSave();
    applyTheme();
    M5.Display.setBrightness(screenBrightness());
    rebuildPage();
    ok();
    return;
  }
  JsonDocument d;
  JsonArray fields = d["fields"].to<JsonArray>();
  for (auto& f : FIELDS) {
    JsonObject o = fields.add<JsonObject>();
    o["key"] = f.key;
    o["label"] = f.label;
    options(f, o["options"].to<JsonArray>());
    o["value"] = *f.value;
  }
  json(d);
}

static void onFiles() {
  if (!allowed() || !card()) return;
  String path = server->arg("path");
  File dir = cleanPath(path) ? SD.open(path) : File();
  if (!dir || !dir.isDirectory()) return refuse(404, "No such folder");
  JsonDocument d;
  JsonArray list = d.to<JsonArray>();
  int n = 0;
  for (File f = dir.openNextFile(); f && n < 200; f = dir.openNextFile(), n++) {
    JsonObject o = list.add<JsonObject>();
    o["name"] = String(f.name());
    o["dir"] = f.isDirectory();
    o["size"] = (uint32_t)f.size();
  }
  json(d);
}

static void onDownload() {
  if (!allowed() || !card()) return;
  String path = server->arg("path");
  File f = cleanPath(path) ? SD.open(path) : File();
  if (!f || f.isDirectory()) return refuse(404, "No such file");
  String lower = path;
  lower.toLowerCase();
  const char* picture = lower.endsWith(".png") ? "image/png" : lower.endsWith(".jpg") || lower.endsWith(".jpeg") ? "image/jpeg" : nullptr;
  if (picture && server->arg("view") == "1") {  // to look at in the page, not to save
    server->streamFile(f, picture);
  } else {
    server->sendHeader("Content-Disposition", "attachment");
    server->streamFile(f, "application/octet-stream");
  }
  f.close();
}

static void cardRests(int tenths) {  // a busy card needs a moment; the watchdog must not mind
  for (int i = 0; i < tenths; i++) delay(100), esp_task_wdt_reset();
}
static bool uploading;
static String uploadTo;  // written beside this name, and renamed over it once whole
static String uploadProblem;
static uint32_t uploadKept;  // bytes the card has confirmed

// A write the card accepts can still be lost until the file is closed, and a busy card now and
// then refuses a block. So each block is committed on its own, and checked by its size.
static bool uploadWrite(const uint8_t* data, size_t n) {
  String draft = uploadTo + ".new";
  for (int attempt = 0; attempt < 6; attempt++) {
    cardRests(attempt * 3);
    if (attempt == 3) storeRemount();
    File f = SD.open(draft, FILE_APPEND);
    if (!f) continue;
    size_t have = f.size();
    if (have < uploadKept || have > uploadKept + n)
      return Serial.printf("sd: upload file is %u, expected %u..%u\n", (unsigned)have, (unsigned)uploadKept, (unsigned)(uploadKept + n)), f.close(), false;
    size_t at = have - uploadKept;
    if (at < n) f.write(data + at, n - at);
    f.close();
    File check = SD.open(draft);
    have = check ? check.size() : 0;
    if (check) check.close();
    if (have == uploadKept + n) return uploadKept += n, true;
    Serial.printf("sd: upload attempt %d: file is %u, wanted %u\n", attempt, (unsigned)have, (unsigned)(uploadKept + n));
  }
  return false;
}
static void onUploadPart() {
  HTTPUpload& u = server->upload();
  if (u.status == UPLOAD_FILE_START) {
    uploading = false;
    uploadProblem = "";
    uploadKept = 0;
    String dir = server->arg("path"), name = u.filename;
    if (server->arg("pin") != pin || (int32_t)(lockedUntil - millis()) > 0) uploadProblem = "Wrong PIN";
    else if (!storeReady() || !cleanPath(dir) || !cleanName(name)) uploadProblem = "Cannot save that file there";
    else {
      uploadTo = (dir.endsWith("/") ? dir : dir + "/") + name;
      for (int attempt = 0; attempt < 4 && !uploading; attempt++) {
        cardRests(attempt * 3);
        File f = SD.open(uploadTo + ".new", FILE_WRITE);
        uploading = f;
        if (f) f.close();
      }
    }
    if (!uploadProblem.length() && !uploading) uploadProblem = "The card would not open the file";
  } else if (u.status == UPLOAD_FILE_WRITE) {
    lastUse = millis();
    if (uploading && !uploadProblem.length() && !uploadWrite(u.buf, u.currentSize)) uploadProblem = "The card is busy: send it again";
  } else if (uploading) {
    uploading = false;
    String draft = uploadTo + ".new";
    if (u.status == UPLOAD_FILE_END && !uploadProblem.length()) {
      File f = SD.open(draft);
      bool whole = f && f.size() == u.totalSize;  // a write the card refused leaves it short
      if (f) f.close();
      if (whole && SD.exists(uploadTo)) SD.remove(uploadTo);
      if (!whole || !SD.rename(draft, uploadTo)) uploadProblem = "It did not reach the card: send it again";
    }
    if (SD.exists(draft)) SD.remove(draft);
  }
}
static void onUploadDone() {
  if (!allowed()) return;
  if (uploadProblem.length()) return refuse(500, uploadProblem.c_str());
  rebuildPage();
  ok();
}

// New firmware. It is only staged here: installing it takes a tap on the device.
static void onUpdatePart() {
  HTTPUpload& u = server->upload();
  static bool accepted = false;
  if (u.status == UPLOAD_FILE_START) {
    accepted = server->arg("pin") == pin && (int32_t)(lockedUntil - millis()) <= 0;
    if (accepted) updateStart(server->arg("size").toInt());
  } else if (!accepted) {
    return;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    lastUse = millis();
    updateChunk(u.buf, u.currentSize);
  } else if (u.status == UPLOAD_FILE_END) {
    updateFinish();
  } else {
    updateCancel();
  }
}
static void onUpdateDone() {
  if (!allowed()) return;
  if (!updateWaiting()) return refuse(400, updateProblem().length() ? updateProblem().c_str() : "No file arrived");
  ok();
}

static void onDelete() {
  if (!allowed() || !card()) return;
  String path = server->arg("path");
  File f = cleanPath(path) && path != "/" ? SD.open(path) : File();
  if (!f) return refuse(404, "No such file");
  bool folder = f.isDirectory();
  f.close();
  if (!(folder ? SD.rmdir(path) : SD.remove(path)))
    return refuse(500, folder ? "Only an empty folder can be deleted" : "Could not delete");
  rebuildPage();
  ok();
}

static void onRename() {
  if (!allowed() || !card()) return;
  String path = server->arg("path"), name = server->arg("name");
  if (!cleanPath(path) || path == "/" || !cleanName(name)) return refuse(400, "Not a usable name");
  String to = path.substring(0, path.lastIndexOf('/') + 1) + name;
  if (SD.exists(to)) return refuse(409, "That name is taken");
  if (!SD.rename(path, to)) return refuse(500, "Could not rename");
  rebuildPage();
  ok();
}

static void onMkdir() {
  if (!allowed() || !card()) return;
  String path = server->arg("path");
  if (!cleanPath(path) || SD.exists(path)) return refuse(400, "Could not create that folder");
  bool made = false;
  for (int attempt = 0; attempt < 4 && !made; attempt++) {
    cardRests(attempt * 3);
    made = SD.mkdir(path);
  }
  if (!made) return refuse(400, "Could not create that folder");
  rebuildPage();
  ok();
}

// The editor works on both kinds: scripts, and the apps that draw on the screen.
static bool wantsApp() { return server->arg("app") == "1"; }
static String codePath(const String& name) { return String(wantsApp() ? "/owly/apps/" : "/owly/scripts/") + name; }

static void onScripts() {
  if (!allowed() || !card()) return;
  String names[40];
  int n = wantsApp() ? scriptApps(names, 40) : scriptList(names, 40);
  JsonDocument d;
  JsonArray list = d.to<JsonArray>();
  for (int i = 0; i < n; i++) list.add(names[i]);
  json(d);
}

static void onScript() {  // read or save one
  if (!allowed() || !card()) return;
  String name = server->arg("name");
  if (!cleanName(name) || !name.endsWith(".lua")) return refuse(400, "The name must end in .lua");
  String path = codePath(name);
  if (server->method() == HTTP_POST) {
    const String& code = server->arg("plain");
    if (code.length() > 32 * 1024) return refuse(413, "Scripts are limited to 32 KB");
    SD.mkdir(wantsApp() ? "/owly/apps" : "/owly/scripts");
    if (!storeWrite(path, std::string(code.c_str(), code.length()))) return refuse(500, "Could not save");
    rebuildPage();
    // A draft with a mistake is still saved; the reply says what is wrong with it.
    String mistake = scriptCheck(name, code.c_str(), code.length());
    return mistake.length() ? server->send(200, "text/plain", mistake) : ok();
  }
  File f = SD.open(path);
  if (!f) return refuse(404, "No such script");
  server->streamFile(f, "text/plain");
  f.close();
}

static void onRun() {
  if (!allowed() || !card()) return;
  String name = server->arg("name");
  if (wantsApp()) {  // the screen takes it from here, replacing whatever runs
    if (!cleanName(name) || !SD.exists(codePath(name))) return refuse(404, "No such app");
    st.openApp = name;
  } else if (!cleanName(name) || !scriptRun(name)) {
    return refuse(409, "Another script is running");
  }
  ok();
}
static void onStartup() {  // the script that runs by itself: read it, or set it ("" for none)
  if (!allowed()) return;
  if (server->method() == HTTP_POST) {
    String name = server->arg("name");
    if (name.length() && (!cleanName(name) || !SD.exists("/owly/scripts/" + name))) return refuse(404, "No such script");
    scriptSetStartup(name);
    rebuildPage();
    return ok();
  }
  server->send(200, "text/plain", cfg.startup);
}
static void onStop() {
  if (!allowed()) return;
  scriptStop();
  ok();
}
static void onLog() {
  if (!allowed()) return;
  JsonDocument d;
  d["running"] = scriptRunning();
  d["log"] = scriptLog();
  json(d);
}

static void onWifi() {
  if (!allowed()) return;
  String ssid = server->arg("ssid");
  if (!ssid.length() || ssid.length() > 32 || server->arg("pass").length() > 63) return refuse(400, "Check the name");
  netSave(ssid, server->arg("pass"));
  rebuildPage();
  ok();
}
static void onNetworks() {  // names only: a saved password never leaves the device
  if (!allowed()) return;
  JsonDocument d;
  JsonArray list = d.to<JsonArray>();
  for (int i = 0; i < netKnownCount(); i++) list.add(netKnownName(i));
  json(d);
}
static void onForget() {
  if (!allowed()) return;
  netForget(server->arg("ssid"));
  rebuildPage();
  ok();
}

// The computer bridge, for whoever opens this page. It is the public program, nothing of yours,
// so no PIN. The installers are told where to fetch it from.
static void sendBridge(const char* body, const char* name, bool windows) {
  lastUse = millis();
  String text = body;
  text.replace("__OWLY__", netAddress());
  text.replace("__CODE__", board::unitTag());  // so the installer chooses this Owly
  if (windows) text.replace("\n", "\r\n");  // batch files need Windows line endings
  server->sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
  server->send(200, "application/octet-stream", text);
}

static void serve() {
  if (serving) return;
  server = new WebServer(80);
  static const char* headers[] = {"X-Pin", "If-None-Match"};
  server->collectHeaders(headers, 2);
  server->on("/", [] {  // the page only changes with the firmware: a reload costs a 304, not 27 KB
    lastUse = millis();
    static const String tag = String("\"") + OWLY_VERSION + " " + __DATE__ + " " + __TIME__ + "\"";
    server->sendHeader("ETag", tag);
    server->sendHeader("Cache-Control", "no-cache");
    if (server->header("If-None-Match") == tag) return server->send(304);
    server->send_P(200, "text/html", PAGE_HTML);
  });
  server->on("/bridge/owly.py", [] { sendBridge(BRIDGE_PY, "owly.py", false); });
  server->on("/bridge/windows", [] { sendBridge(INSTALL_WINDOWS, "install-owly.cmd", true); });
  server->on("/bridge/unix", [] { sendBridge(INSTALL_UNIX, "install-owly.sh", false); });
  server->on("/api/status", onStatus);
  server->on("/api/time", HTTP_POST, onTime);
  server->on("/api/message", HTTP_POST, onMessage);
  server->on("/api/shot", HTTP_POST, onShot);
  server->on("/api/place", HTTP_POST, onPlace);
  server->on("/api/weather", HTTP_POST, onWeather);
  server->on("/api/cards", onCards);
  server->on("/api/card", HTTP_POST, onCard);
  server->on("/api/settings", onSettings);
  server->on("/api/files", onFiles);
  server->on("/api/download", onDownload);
  server->on("/api/upload", HTTP_POST, onUploadDone, onUploadPart);
  server->on("/api/update", HTTP_POST, onUpdateDone, onUpdatePart);
  server->on("/api/delete", HTTP_POST, onDelete);
  server->on("/api/rename", HTTP_POST, onRename);
  server->on("/api/mkdir", HTTP_POST, onMkdir);
  server->on("/api/scripts", onScripts);
  server->on("/api/script", onScript);
  server->on("/api/run", HTTP_POST, onRun);
  server->on("/api/startup", onStartup);
  server->on("/api/stop", HTTP_POST, onStop);
  server->on("/api/log", onLog);
  server->on("/api/wifi", HTTP_POST, onWifi);
  server->on("/api/networks", onNetworks);
  server->on("/api/forget", HTTP_POST, onForget);
  server->begin();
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
    server->stop();
    delete server;
    server = nullptr;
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
  wrong = 0, lockedUntil = 0;
  for (String& g : guessed) g = "";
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
        rebuildPage();
        return;
      }
    netOff();
    netScan(true);
    problem = "No saved network is in range";
    toast("Wi-Fi", problem, SIGNAL);
    rebuildPage();
  }
  if (mode == NetMode::Off) {  // do not leave the radio on after only looking around
    if (scannedAt && millis() - scannedAt > 90000) netOff();
    return;
  }
  if (mode == NetMode::Station) {
    if (netOnline()) {
      if (!serving) Serial.printf("wifi: joined, address %s\n", WiFi.localIP().toString().c_str()), serve(), rebuildPage();
      askTime();
    } else if (!serving && millis() - joinStarted > JOIN_MS) {
      Serial.printf("wifi: join failed, status %d\n", (int)WiFi.status());
      netOff();
      problem = "Could not join. Password changed?";
      failed = joined;
      rebuildPage();
      return;
    }
  }
  if (serving) {
    disableLoopWDT();  // sending a large file takes longer than the watchdog allows
    server->handleClient();
    enableLoopWDT();
  }
  if (millis() - lastUse > IDLE_OFF_MS && !cableIn()) {
    netOff();
    toast("Wi-Fi", "Turned off after 15 quiet minutes", SIGNAL);
    rebuildPage();
  }
}

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/web.h"

#include <ArduinoJson.h>
#include <Arduino.h>
#include <WebServer.h>
#include <esp_task_wdt.h>

#include "hal/clock.h"
#include "hal/panel.h"
#include "core/data/inbox.h"
#include "core/text/plain_text.h"
#include "core/data/cards.h"
#include "core/data/place.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "core/store.h"
#include "core/look/theme.h"
#include "core/version.h"
#include "hal/board.h"
#include "hal/fx.h"
#include "hal/ota.h"
#include "hal/power.h"
#include "net/ble.h"
#include "script/script.h"
#include "services/bridge_files.h"
#include "services/web_page.h"

static WebServer* server = nullptr;
static int wrong = 0;
static uint32_t lockedUntil = 0;
static String guessed[4];  // the latest wrong PINs: saying one again is not a new guess

static void refuse(int code, const char* why) { server->send(code, "text/plain", why); }

static bool allowed(bool counts = true) {  // counts: somebody is using the page, so Wi-Fi stays on
  if (counts) netUsed();
  if ((int32_t)(lockedUntil - millis()) > 0) {
    refuse(429, "Too many wrong PINs. Wait a minute.");
    return false;
  }
  String given = server->header("X-Pin");
  if (!given.length()) given = server->arg("pin");
  if (given == netPin()) {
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
  if (!allowed(false)) return;  // the page asks every few seconds: an open tab must not keep Wi-Fi on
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
    netTimezone(off * 60L);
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

static void onWeather() {  // a reading the open page looked up, in the units of core/data/weather.h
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
    themeChoose();
    panel::light(screenBrightness());
    st.rebuild = true;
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
  File dir = cleanPath(path) ? disk().open(path) : File();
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
  File f = cleanPath(path) ? disk().open(path) : File();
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
    File f = disk().open(draft, FILE_APPEND);
    if (!f) continue;
    size_t have = f.size();
    if (have < uploadKept || have > uploadKept + n)
      return Serial.printf("sd: upload file is %u, expected %u..%u\n", (unsigned)have, (unsigned)uploadKept, (unsigned)(uploadKept + n)), f.close(), false;
    size_t at = have - uploadKept;
    if (at < n) f.write(data + at, n - at);
    f.close();
    File check = disk().open(draft);
    have = check ? check.size() : 0;
    if (check) check.close();
    if (have == uploadKept + n) return uploadKept += n, true;
    Serial.printf("sd: upload attempt %d: file is %u, wanted %u\n", attempt, (unsigned)have, (unsigned)(uploadKept + n));
  }
  return false;
}
static void uploadBegins(const HTTPUpload& u) {
  uploading = false;
  uploadProblem = "";
  uploadKept = 0;
  String dir = server->arg("path"), name = u.filename;
  if (server->arg("pin") != netPin() || (int32_t)(lockedUntil - millis()) > 0) uploadProblem = "Wrong PIN";
  else if (!storeReady() || !cleanPath(dir) || !cleanName(name)) uploadProblem = "Cannot save that file there";
  else {
    uploadTo = (dir.endsWith("/") ? dir : dir + "/") + name;
    for (int attempt = 0; attempt < 4 && !uploading; attempt++) {
      cardRests(attempt * 3);
      File f = disk().open(uploadTo + ".new", FILE_WRITE);
      uploading = f;
      if (f) f.close();
    }
  }
  if (!uploadProblem.length() && !uploading) uploadProblem = "The card would not open the file";
}
static void uploadEnds(const HTTPUpload& u) {
  uploading = false;
  String draft = uploadTo + ".new";
  if (u.status == UPLOAD_FILE_END && !uploadProblem.length()) {
    File f = disk().open(draft);
    bool whole = f && f.size() == u.totalSize;  // a write the card refused leaves it short
    if (f) f.close();
    if (whole && disk().exists(uploadTo)) disk().remove(uploadTo);
    if (!whole || !disk().rename(draft, uploadTo)) uploadProblem = "It did not reach the card: send it again";
  }
  if (disk().exists(draft)) disk().remove(draft);
}
static void onUploadPart() {
  HTTPUpload& u = server->upload();
  if (u.status == UPLOAD_FILE_START) {
    uploadBegins(u);
  } else if (u.status == UPLOAD_FILE_WRITE) {
    netUsed();
    if (uploading && !uploadProblem.length() && !uploadWrite(u.buf, u.currentSize)) uploadProblem = "The card is busy: send it again";
  } else if (uploading) {
    uploadEnds(u);
  }
}
static void onUploadDone() {
  if (!allowed()) return;
  if (uploadProblem.length()) return refuse(500, uploadProblem.c_str());
  st.rebuild = true;
  ok();
}

// New firmware. It is only staged here: installing it takes a tap on the device.
static void onUpdatePart() {
  HTTPUpload& u = server->upload();
  static bool accepted = false;
  if (u.status == UPLOAD_FILE_START) {
    accepted = server->arg("pin") == netPin() && (int32_t)(lockedUntil - millis()) <= 0;
    if (accepted) updateStart(server->arg("size").toInt());
  } else if (!accepted) {
    return;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    netUsed();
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
  File f = cleanPath(path) && path != "/" ? disk().open(path) : File();
  if (!f) return refuse(404, "No such file");
  bool folder = f.isDirectory();
  f.close();
  if (!(folder ? disk().rmdir(path) : disk().remove(path)))
    return refuse(500, folder ? "Only an empty folder can be deleted" : "Could not delete");
  st.rebuild = true;
  ok();
}

static void onRename() {
  if (!allowed() || !card()) return;
  String path = server->arg("path"), name = server->arg("name");
  if (!cleanPath(path) || path == "/" || !cleanName(name)) return refuse(400, "Not a usable name");
  String to = path.substring(0, path.lastIndexOf('/') + 1) + name;
  if (disk().exists(to)) return refuse(409, "That name is taken");
  if (!disk().rename(path, to)) return refuse(500, "Could not rename");
  st.rebuild = true;
  ok();
}

static void onMkdir() {
  if (!allowed() || !card()) return;
  String path = server->arg("path");
  if (!cleanPath(path) || disk().exists(path)) return refuse(400, "Could not create that folder");
  bool made = false;
  for (int attempt = 0; attempt < 4 && !made; attempt++) {
    cardRests(attempt * 3);
    made = disk().mkdir(path);
  }
  if (!made) return refuse(400, "Could not create that folder");
  st.rebuild = true;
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
    disk().mkdir(wantsApp() ? "/owly/apps" : "/owly/scripts");
    if (!storeWrite(path, std::string(code.c_str(), code.length()))) return refuse(500, "Could not save");
    st.rebuild = true;
    // A draft with a mistake is still saved; the reply says what is wrong with it.
    String mistake = scriptCheck(name, code.c_str(), code.length());
    return mistake.length() ? server->send(200, "text/plain", mistake) : ok();
  }
  File f = disk().open(path);
  if (!f) return refuse(404, "No such script");
  server->streamFile(f, "text/plain");
  f.close();
}

static void onRun() {
  if (!allowed() || !card()) return;
  String name = server->arg("name");
  if (wantsApp()) {  // the screen takes it from here, replacing whatever runs
    if (!cleanName(name) || !disk().exists(codePath(name))) return refuse(404, "No such app");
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
    if (name.length() && (!cleanName(name) || !disk().exists("/owly/scripts/" + name))) return refuse(404, "No such script");
    scriptSetStartup(name);
    st.rebuild = true;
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
  st.rebuild = true;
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
  st.rebuild = true;
  ok();
}

// The computer bridge, for whoever opens this page. It is the public program, nothing of yours, so no PIN.
static void asDownload(const char* name) {
  netUsed();
  server->sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
}

static void sendBridge() {
  asDownload("owly.py");
  server->send_P(200, "application/octet-stream", reinterpret_cast<const char*>(BRIDGE_PY), sizeof(BRIDGE_PY));
}

// An installer is told where to fetch the bridge from, and which Owly it came from.
static void sendInstaller(const char* body, const char* name, bool windows) {
  String text = body;
  text.replace("__OWLY__", netAddress());
  text.replace("__CODE__", board::unitTag());
  if (windows) text.replace("\n", "\r\n");  // batch files need Windows line endings
  asDownload(name);
  server->send(200, "application/octet-stream", text);
}

static void start() {
  wrong = 0, lockedUntil = 0;
  for (String& g : guessed) g = "";
  server = new WebServer(80);
  static const char* headers[] = {"X-Pin", "If-None-Match"};
  server->collectHeaders(headers, 2);
  server->on("/", [] {  // the page only changes with the firmware: a reload costs a 304, not 27 KB
    netUsed();
    static const String tag = String("\"") + OWLY_VERSION + " " + __DATE__ + " " + __TIME__ + "\"";
    server->sendHeader("ETag", tag);
    server->sendHeader("Cache-Control", "no-cache");
    if (server->header("If-None-Match") == tag) return server->send(304);
    server->send_P(200, "text/html", PAGE_HTML);
  });
  server->on("/bridge/owly.py", sendBridge);
  server->on("/bridge/windows", [] { sendInstaller(INSTALL_WINDOWS, "install-owly.cmd", true); });
  server->on("/bridge/unix", [] { sendInstaller(INSTALL_UNIX, "install-owly.sh", false); });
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
}

static void stop() {
  server->stop();
  delete server;
  server = nullptr;
}

static void poll() { server->handleClient(); }

const NetPage WEB_PAGE = {start, poll, stop};

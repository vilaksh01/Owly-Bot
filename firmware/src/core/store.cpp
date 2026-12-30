// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/store.h"

#include <ArduinoJson.h>
#include <time.h>

#include <vector>

#include "core/config.h"
#include "core/state.h"

static const size_t LOG_LIMIT = 256 * 1024;  // then the log is rotated once
static const size_t SOUND_LIMIT = 300 * 1024;

static bool ready = false, saveMessages = false, usageDirty = false;
static uint32_t usageChangedAt = 0;
static std::vector<String> importantWords, quietApps;
static const Drive* drive = nullptr;
static JsonDocument names;  // address -> the name you gave it

static void useDefaults() {
  importantWords.assign(VIP_WORDS, VIP_WORDS + sizeof(VIP_WORDS) / sizeof(*VIP_WORDS));
}

static void readList(JsonVariant from, std::vector<String>& into) {
  if (!from.is<JsonArray>()) return;
  into.clear();
  for (JsonVariant v : from.as<JsonArray>()) into.push_back(v.as<String>());
}

static void writeConfig() {
  JsonDocument d;
  for (auto& w : importantWords) d["vip_words"].add(w);
  for (auto& a : quietApps) d["quiet_apps"].add(a);
  d["save_messages"] = saveMessages;
  std::string text;
  serializeJsonPretty(d, text);
  storeWrite("/owly/config.json", text);
}

static void loadConfig() {
  const char* path = "/owly/config.json";
  JsonDocument d;
  if (!disk().exists(path)) {  // write the defaults so there is something to edit
    writeConfig();
    return;
  }
  File f = disk().open(path);
  if (!deserializeJson(d, f)) {
    readList(d["vip_words"], importantWords);
    readList(d["quiet_apps"], quietApps);
    saveMessages = d["save_messages"] | false;
    // Older versions began with YouTube and Instagram silenced. Nothing is quiet unless you chose it.
    if (quietApps.size() == 2 && quietApps[0] == "com.google.ios.youtube" && quietApps[1] == "com.instagram") {
      quietApps.clear();
      f.close();
      writeConfig();
      return;
    }
  } else {
    Serial.println("sd: config.json is not valid JSON, using defaults");
  }
  f.close();
}

static String stamp() {
  if (!st.clockSet) return "no-clock";
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  char s[24];
  strftime(s, sizeof(s), "%Y-%m-%d %H:%M:%S", &t);
  return s;
}

static String quoted(String s) {
  s.replace("\"", "\"\"");
  return "\"" + s + "\"";
}

static void append(const String& path, const String& line) {
  if (!ready) return;
  File f = disk().open(path, FILE_APPEND);
  if (!f) return;
  f.println(line);
  size_t size = f.size();
  f.close();
  if (size > LOG_LIMIT) {
    disk().remove(path + ".old");
    disk().rename(path, path + ".old");
  }
}

static void loadUsage() {
  if (!disk().exists("/owly/usage.json")) return;
  File f = disk().open("/owly/usage.json");
  if (!f) return;
  JsonDocument d;
  if (deserializeJson(d, f)) { f.close(); return; }
  f.close();
  uint32_t saved = d["saved"] | 0u;
  uint32_t passed = st.clockSet && saved && time(nullptr) > saved ? time(nullptr) - saved : 0;
  int i = 0;
  for (JsonObject o : d["usage"].as<JsonArray>()) {
    if (i == MAX_USAGE) break;
    // A card with nothing current to say is not brought back: the account may have been renamed or
    // signed out. A computer that still has it announces it again within half a minute.
    uint32_t h5 = o["h5left"] | 0u, d7 = o["d7left"] | 0u;
    if ((h5 <= passed && d7 <= passed) || ((o["h5"] | -1) < 0 && (o["d7"] | -1) < 0)) continue;
    Usage& u = st.usage[i++];
    u.used = true;
    u.agent = o["agent"] | "";
    u.account = o["acct"] | "";
    u.h5 = o["h5"] | -1;
    u.d7 = o["d7"] | -1;
    if (h5) u.h5Reset = millis() + (h5 > passed ? (h5 - passed) * 1000 : 1);
    if (d7) u.d7Reset = millis() + (d7 > passed ? (d7 - passed) * 1000 : 1);
    u.seenMs = millis() - min<uint32_t>(passed, 2000000) * 1000;
  }
}

static uint32_t secondsLeft(uint32_t deadline) {
  int32_t ms = deadline ? (int32_t)(deadline - millis()) : 0;
  return ms > 0 ? ms / 1000 : 0;
}

static void saveUsage() {
  JsonDocument d;
  d["saved"] = st.clockSet ? (uint32_t)time(nullptr) : 0;
  JsonArray list = d["usage"].to<JsonArray>();
  for (auto& u : st.usage) {
    if (!u.used || u.test) continue;
    JsonObject o = list.add<JsonObject>();
    o["agent"] = u.agent;
    o["acct"] = u.account;
    o["h5"] = u.h5;
    o["d7"] = u.d7;
    o["h5left"] = secondsLeft(u.h5Reset);
    o["d7left"] = secondsLeft(u.d7Reset);
  }
  std::string text;
  serializeJson(d, text);
  storeWrite("/owly/usage.json", text);
}

void storeRemount() {  // a card stuck busy answers again once it is selected afresh
  if (!ready) return;
  ready = drive->mount();
}

void storeBegin(const Drive& given) {
  useDefaults();
  drive = &given;
  ready = drive->mount();
  if (!ready) {
    Serial.println("sd: no card, or not FAT32");
    return;
  }
  if (disk().exists("/companion") && !disk().exists("/owly")) disk().rename("/companion", "/owly");  // older builds
  disk().mkdir("/owly");
  disk().mkdir("/owly/sounds");
  disk().mkdir("/owly/wallpapers");
  loadConfig();
  loadUsage();
  if (disk().exists("/owly/names.json")) {
    File f = disk().open("/owly/names.json");
    if (f && deserializeJson(names, f)) names.clear();
    f.close();
  }
  uint32_t counting = millis();
  (void)drive->used();  // the first count of the free space reads the card's table; later ones are quick, so it is paid here, once
  Serial.printf("sd: ready, %llu MB (free space counted in %u ms)\n", drive->size() / (1024 * 1024), (unsigned)(millis() - counting));
}

fs::FS& disk() {
  static fs::FS none{fs::FSImplPtr()};
  return drive ? drive->files : none;
}
uint64_t storeRoom() { return ready ? drive->room() : 0; }
uint64_t storeUsed() { return ready ? drive->used() : 0; }
bool storeReady() { return ready; }
void storePretendNoCard() { ready = false; }

bool storeRead(const String& path, std::string& out, size_t limit) {
  out.clear();
  if (!ready) return false;
  File f = disk().open(path);
  if (!f || f.isDirectory() || f.size() > limit) return false;
  size_t want = f.size(), got = 0;
  out.resize(want);
  while (got < want) {  // not readString(): that waits a second at the end of every file
    size_t n = f.read((uint8_t*)&out[got], want - got);
    if (!n || n > want - got) break;
    got += n;
  }
  if (got != want) out.clear();
  return got == want;
}

bool storeWrite(const String& path, const std::string& text) {
  if (!ready) return false;
  String draft = path + ".new";
  for (int attempt = 1; attempt <= 3; attempt++) {
    File f = disk().open(draft, FILE_WRITE);
    if (!f) continue;
    bool whole = f.write((const uint8_t*)text.data(), text.size()) == text.size();
    f.close();  // where a buffered write really happens, and fails without saying so
    std::string back;
    if (!whole || !storeRead(draft, back, text.size()) || back != text) {
      Serial.printf("sd: %s did not reach the card (attempt %d)\n", path.c_str(), attempt);
      continue;
    }
    if (disk().exists(path)) disk().remove(path);
    for (int n = 0; n < 3; n++)
      if (disk().rename(draft, path)) return true;
    return false;  // the draft stays, so the text is not lost
  }
  disk().remove(draft);
  return false;
}

void storePoll() {
  if (ready && usageDirty && millis() - usageChangedAt > 15000) {  // spare the card
    usageDirty = false;
    saveUsage();
  }
}

void storeFlush() {
  if (ready && usageDirty) usageDirty = false, saveUsage();
}

String storeSummary() {
  if (!ready) return "No card (or not FAT32)";
  return String((uint32_t)((drive->size() + 500000000ULL) / 1000000000ULL)) + " GB, folder /owly";
}

bool storeImportant(const String& text) {
  String t = text;
  t.toLowerCase();
  for (auto w : importantWords) {
    w.toLowerCase();
    if (w.length() && t.indexOf(w) >= 0) return true;
  }
  return false;
}

bool storeQuietApp(const String& appId) {
  for (auto& a : quietApps)
    if (a.length() && appId.indexOf(a) >= 0) return true;
  return false;
}

void storeMessage(const String& app, const String& title, const String& body) {
  if (saveMessages)
    append("/owly/messages.csv", stamp() + "," + quoted(app) + "," + quoted(title) + "," + quoted(body));
}

void storeDecision(const char* decision) {
  const Ask& a = st.ask;
  append("/owly/approvals.csv", stamp() + "," + decision + "," + quoted(a.agent) + "," + quoted(a.account) +
                                         "," + quoted(a.host) + "," + quoted(a.tool) + "," + quoted(a.hint));
}

void storeUsageChanged() {
  if (!usageDirty) usageChangedAt = millis();
  usageDirty = true;
}

String storeImportantWords() {
  String out;
  for (auto& w : importantWords) out += (out.length() ? ", " : "") + w;
  return out;
}

void storeSetImportantWords(const String& list) {
  importantWords.clear();
  int from = 0;
  while (from <= (int)list.length()) {
    int comma = list.indexOf(',', from);
    if (comma < 0) comma = list.length();
    String piece = list.substring(from, comma);
    piece.trim();
    if (piece.length()) importantWords.push_back(piece);
    from = comma + 1;
  }
  if (ready) writeConfig();
}

String storeDeviceName(const String& id) { return names[id] | ""; }

void storeSetDeviceName(const String& id, const String& name) {
  if (name.length()) names[id] = name;
  else names.remove(id);
  if (!ready) return;
  std::string text;
  serializeJson(names, text);
  storeWrite("/owly/names.json", text);
}

const uint8_t* storeSound(const char* name, size_t& length) {
  if (!ready) return nullptr;
  String path = String("/owly/sounds/") + name + ".wav";
  if (!disk().exists(path)) return nullptr;
  File f = disk().open(path);
  if (!f) return nullptr;
  length = f.size();
  uint8_t* data = length && length <= SOUND_LIMIT ? (uint8_t*)ps_malloc(length) : nullptr;
  if (data && f.read(data, length) != length) {
    free(data);
    data = nullptr;
  }
  f.close();
  return data;
}

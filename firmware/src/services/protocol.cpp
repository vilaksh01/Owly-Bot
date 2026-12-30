// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/protocol.h"
#include "core/data/inbox.h"
#include "core/text/plain_text.h"
#include "core/data/place.h"
#include "core/settings.h"
#include "services/sync.h"
#include "net/net.h"
#include "core/music/media.h"

#include <ArduinoJson.h>
#include <Arduino.h>

#include "net/ble.h"
#include "hal/clock.h"
#include "hal/fx.h"
#include "services/pet_life.h"
#include "services/owl.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/power.h"
#include "core/look/theme.h"
#include "services/play.h"

static const uint32_t SESSION_TTL_MS = 30UL * 60 * 1000;
static const uint32_t DESKTOP_TTL_MS = 35UL * 1000;  // desktop heartbeats every ~10 s

static String skipped;  // question you chose to answer at the computer

static Session* findSession(uint16_t conn, const String& sid) {
  for (auto& s : st.sessions)
    if (s.used && s.conn == conn && s.sid == sid) return &s;
  return nullptr;
}

static Session* takeSession(uint16_t conn, const String& sid) {
  Session* s = findSession(conn, sid);
  if (s) return s;
  Session* oldest = &st.sessions[0];
  for (auto& c : st.sessions) {
    if (!c.used) { oldest = &c; break; }
    if (c.seenMs < oldest->seenMs) oldest = &c;
  }
  *oldest = Session();
  oldest->used = true;
  oldest->conn = conn;
  oldest->sid = sid;
  return oldest;
}

static Usage* takeUsage(const String& agent, const String& account) {
  Usage* slot = nullptr;
  for (auto& u : st.usage)
    if (u.used && u.agent == agent && u.account == account) return &u;
  for (auto& u : st.usage) {
    if (!u.used) { slot = &u; break; }
    if (!slot || u.seenMs < slot->seenMs) slot = &u;
  }
  *slot = Usage();
  slot->used = true;
  slot->agent = agent;
  slot->account = account;
  return slot;
}

static void raiseAsk(uint16_t conn, const String& id, JsonDocument& d, const char* agent,
                     const char* tool, const char* hint) {
  if (id == skipped) return;  // desktop heartbeats repeat it
  if (st.ask.active) {
    // One question at a time. A second one falls back to the computer's own prompt.
    if (st.ask.id != id) {
      JsonDocument r;
      r["cmd"] = "busy";
      r["id"] = id;
      String out;
      serializeJson(r, out);
      bleSend(conn, out);
    }
    return;
  }
  st.ask.active = true;
  st.ask.conn = conn;
  st.ask.id = id;
  st.ask.agent = plain(agent, 12);
  st.ask.account = plain(d["acct"] | "", 16);
  st.ask.host = deviceName(d["host"] | "");
  st.ask.tool = plain(tool, 24);
  st.ask.hint = plain(hint, 200);
  st.ask.optionCount = 0;
  for (const char* option : d["options"].as<JsonArray>())
    if (st.ask.optionCount < 4) st.ask.options[st.ask.optionCount++] = plain(option ? option : "", 34);
  st.ask.sinceMs = millis();
  st.dirty = true;
  alert(Alert::Strong, SIGNAL);
}

// Claude desktop app heartbeat: counts, a status line, and maybe a permission prompt.
static void desktopHeartbeat(uint16_t conn, JsonDocument& d) {
  int running = d["running"] | 0, waiting = d["waiting"] | 0, total = d["total"] | 0;
  Session* s = takeSession(conn, "desktop");
  String before = s->state;
  s->agent = "claude";
  s->account = "desktop";
  s->state = waiting ? "waiting" : running ? "running" : "idle";
  s->msg = plain(d["msg"] | "", 60);
  if (!s->msg.length()) s->msg = String(total) + " sessions";
  s->seenMs = millis();
  st.dirty = true;
  if (before == "running" && s->state == "idle") {
    toast("Agent", "Claude desktop finished", SIGNAL);
    alert(Alert::Soft);
  }

  JsonObject p = d["prompt"];
  if (!p.isNull()) {
    raiseAsk(conn, String(p["id"] | ""), d, "claude", p["tool"] | "", p["hint"] | "");
  } else if (st.ask.active && st.ask.conn == conn && st.ask.agent == "claude" && !st.ask.host.length()) {
    st.ask.active = false;  // answered on the computer
  }
}

static void onHello(uint16_t conn, JsonDocument& d) {
  bleHello(conn, deviceName(d["host"] | "computer"), plain(d["os"] | "", 8));
}

// A message pushed by a computer or script
static void onNote(uint16_t conn, JsonDocument& d) {
  static uint32_t next = 0xF0000000;  // above LOCAL_IDS, separate from events
  addMessage(next++, d["app"] | "Computer", d["title"] | "", d["body"] | "", SIGNAL);
  for (auto& device : st.devices)
    if (device.used && device.conn == conn) st.notes[0].source = device.name;
  st.unread = min(st.unread + 1, st.noteCount);
  toast(st.notes[0].app + ": " + st.notes[0].title, st.notes[0].body, st.notes[0].color);
  st.toast.uid = st.notes[0].uid;
  alert(Alert::Normal, SIGNAL);
}

// Which game is in front, and optionally what to hold for it
static void onGame(uint16_t, JsonDocument& d) {
  char name[32];
  strlcpy(name, d["name"] | "", sizeof(name));
  if (name[0]) playSetGame(name);
  int held = d["object"] | -1;
  if (held >= 0 && held < (int)PlayObject::Mouse) playSetObject((PlayObject)held);
  st.dirty = true;
}

static void onActions(uint16_t conn, JsonDocument& d) {
  Actions* sheet = st.deckOf(conn);
  for (auto& a : st.decks)
    if (!sheet && !a.count) sheet = &a;
  if (!sheet) sheet = &st.decks[0];
  sheet->conn = conn;
  sheet->count = 0;
  for (const char* name : d["list"].as<JsonArray>())
    if (sheet->count < Actions::MAX) sheet->label[sheet->count++] = plain(name ? name : "", 24);
  for (int i = 0; i < sheet->count; i++) sheet->icon[i] = d["icons"][i] | "";
  st.dirty = true;
}

// What a computer is playing
static void onPlaying(uint16_t conn, JsonDocument& d) {
  static bool wasPlaying[8];
  NowPlaying n;
  n.conn = conn;
  n.playing = d["playing"] | false;
  n.title = plain(d["title"] | "", 64);
  n.artist = plain(d["artist"] | "", 40);
  n.app = plain(d["app"] | "", 16);
  n.duration = d["dur"] | 0.0f;
  n.elapsed = d["pos"] | 0.0f;
  n.repeat = constrain((int)(d["rep"] | 0), 0, 2);
  n.shuffle = (d["shuf"] | 0) != 0;
  n.modes = d["rep"].is<int>() || d["shuf"].is<int>();
  n.atMs = n.changedMs = millis();
  bool started = n.playing && !wasPlaying[conn & 7];
  wasPlaying[conn & 7] = n.playing;
  mediaPublish(n, started);
}

// An agent's state has changed: say so when it matters to you.
static void agentNews(Session& s) {
  const String& state = s.state;
  bool wanted = s.watch && (state == "waiting" || state == "done" || state == "limit" || state == "failed");
  if (state == "waiting" || state == "done")
    addEvent(s.agent, state == "waiting" ? "Needs you" : "Finished",
             s.host.length() ? s.host + " - " + s.msg : s.msg, SIGNAL);
  if (state == "waiting") {
    toast("Agent", s.agent + " needs you: " + s.msg, SIGNAL);
    alert(Alert::Normal, SIGNAL);
  } else if (state == "limit" || state == "failed") {
    toast("Agent", s.agent + (state == "limit" ? " hit a usage limit" : " stopped with an error"), SIGNAL);
    alert(Alert::Normal, SIGNAL);
  } else if (state == "done") {
    petEvent(PetEvent::TaskDone);
    toast("Agent", s.agent + " finished: " + s.msg, SIGNAL);
    alert(Alert::Soft);
  }
  if (wanted) {  // you asked to be told: wake up and be unmistakable
    s.watch = false;
    alert(Alert::Strong, SIGNAL);
  }
}

static void onAgent(uint16_t conn, JsonDocument& d) {
  String sid = d["sid"] | "default";
  String state = d["state"] | "idle";
  if (state == "gone") {
    if (Session* s = findSession(conn, sid)) s->used = false;
    st.dirty = true;
    return;
  }
  Session* s = takeSession(conn, sid);
  String before = s->state;
  s->agent = plain(d["agent"] | "agent", 12);
  s->account = plain(d["acct"] | "", 16);
  s->host = deviceName(d["host"] | "");
  s->state = state;
  if (d["msg"].is<const char*>()) s->msg = plain(d["msg"].as<const char*>(), 60);
  if (d["proj"].is<const char*>()) s->project = plain(d["proj"].as<const char*>(), 24);
  if (d["task"].is<const char*>()) {
    String task = plain(d["task"].as<const char*>(), 140);
    if (task != s->task) {  // a new piece of work
      s->task = task;
      s->reply = s->todoNow = s->sent = "";
      for (String& step : s->steps) step = "";
      s->todoDone = s->todoTotal = 0;
      s->sinceMs = millis() | 1;
    }
  }
  if (d["reply"].is<const char*>()) s->reply = plain(d["reply"].as<const char*>(), 220);
  if (d["todo"].is<JsonObject>()) {
    s->todoDone = d["todo"]["done"] | 0;
    s->todoTotal = d["todo"]["of"] | 0;
    s->todoNow = plain(d["todo"]["now"] | "", 48);
  }
  if (d["doing"].is<const char*>()) {
    String doing = plain(d["doing"].as<const char*>(), 48);
    if (doing != s->steps[2]) {
      s->steps[0] = s->steps[1];
      s->steps[1] = s->steps[2];
      s->steps[2] = doing;
    }
    s->doing = doing;
  }
  if (d["ran"].is<uint32_t>())  // told again after the link dropped: the clock carries on
    s->sinceMs = (millis() - d["ran"].as<uint32_t>() * 1000) | 1;
  if (state == "running" && !s->sinceMs) s->sinceMs = millis() | 1;
  if ((d["heard"] | false) || (state != "running" && state != "waiting")) s->sent = "";
  if (state != "running") s->doing = "";
  if (d["model"].is<const char*>()) s->model = plain(d["model"].as<const char*>(), 16);
  if (d["ctx"].is<int>()) s->context = constrain(d["ctx"].as<int>(), 0, 100);
  if (d["ctxk"].is<int>()) s->contextK = d["ctxk"].as<int>();
  s->seenMs = millis();
  st.dirty = true;
  if (state != before) agentNews(*s);
}

static void onChanges(uint16_t conn, JsonDocument& d) {
  Changes& c = st.changes;
  if (conn != c.conn || c.sid != String(d["sid"] | "")) return;  // an answer to an older question
  static String last;  // it is asked again and again: the same answer must not redraw the page
  String now;
  serializeJson(d, now);
  if (c.loaded && now == last) return;
  last = now;
  c.loaded = true;
  c.problem = plain(d["error"] | "", 40);
  c.files = d["files"] | 0;
  c.added = d["add"] | 0;
  c.removed = d["del"] | 0;
  c.branch = plain(d["branch"] | "", 24);
  c.count = 0;
  for (JsonArray row : d["list"].as<JsonArray>()) {
    if (c.count >= Changes::MAX) break;
    Changes::File& f = c.list[c.count++];
    f.name = plain(row[0] | "", 30);
    f.kind = plain(row[1] | "edit", 4);
    f.added = row[2] | 0;
    f.removed = row[3] | 0;
  }
  c.steps = c.commits = 0;
  for (JsonArray row : d["flow"].as<JsonArray>()) {
    if (c.steps >= Changes::STEPS) break;
    Changes::Step& step = c.flow[c.steps++];
    step.kind = plain(row[0] | "", 8);
    step.title = plain(row[1] | "", 72);
    step.detail = plain(row[2] | "", 200);
    step.ago = plain(row[3] | "", 5);
  }
  for (JsonArray row : d["log"].as<JsonArray>()) {
    if (c.commits >= Changes::COMMITS) break;
    Changes::Commit& commit = c.log[c.commits++];
    commit.hash = plain(row[0] | "", 9);
    commit.subject = plain(row[1] | "", 72);
    commit.ago = plain(row[2] | "", 5);
    commit.ref = plain(row[3] | "", 16);
  }
  st.dirty = true;
}

// Where you are, chosen on a computer
static void onPlace(uint16_t, JsonDocument& d) {
  String name = plain(String(d["name"] | ""), 23);
  float lat = d["lat"] | 0.0f, lon = d["lon"] | 0.0f;
  if (d["off"] | false) weatherForget();
  else weatherSetPlace(name.c_str(), lat, lon);
}

// The readings for it
static void onWeather(uint16_t, JsonDocument& d) {
  Weather w;
  w.valid = true;
  w.tenths = constrain((int)(d["t"] | 0), -900, 700);
  w.code = constrain((int)(d["code"] | 0), 0, 99);
  w.day = (d["day"] | 1) != 0;
  w.high = constrain((int)(d["hi"] | 0), -90, 70), w.low = constrain((int)(d["lo"] | 0), -90, 70);
  w.rain = constrain((int)(d["rain"] | 0), 0, 100), w.wind = constrain((int)(d["wind"] | 0), 0, 255);
  if (weatherPlace().set) weatherSet(w);
}

// Seconds since you last touched that computer
static void onPresence(uint16_t conn, JsonDocument& d) {
  bleActivity(conn, d["idle"] | 0u);
}

// How that computer is doing. The page looks for a new reading by itself, so nothing else is drawn for it.
static void onComputer(uint16_t conn, JsonDocument& d) {
  Computer* c = st.pcOf(conn);
  for (auto& other : st.pcs)
    if (!c && !other.heardMs) c = &other;
  if (!c) c = &st.pcs[0];
  if (c->conn != conn) *c = Computer(), c->conn = conn;
  strlcpy(c->host, deviceName(d["host"] | "").c_str(), sizeof(c->host));
  ComputerReading r;
  r.cpu = d["cpu"] | 0, r.memory = d["mem"] | 0, r.battery = d["bat"] | -1, r.charging = (d["chg"] | 0) != 0;
  if (computerHeard(*c, r, millis())) owlRelieved();
}

// The answer to "copy", "open" or "mode"
static void onDid(uint16_t, JsonDocument& d) {
  String what = d["what"] | "", problem = plain(d["problem"] | "", 60), host = deviceName(d["host"] | "computer");
  if (problem.length()) {
    toast(what == "copy" ? "Not copied" : what == "mode" ? "Not changed" : what == "place" ? "Weather" : "Not opened", problem, SIGNAL);
    alert(Alert::Soft);
  } else {
    toast(what == "copy" ? "Reply copied" : "Project opened", "On " + host, SIGNAL);
  }
}

static void onUsage(uint16_t conn, JsonDocument& d) {
  Usage* u = takeUsage(plain(d["agent"] | "claude", 12), plain(d["acct"] | "default", 16));
  bool fresh = !u->seenMs;
  if (d["host"].is<const char*>()) {  // which computer is signed in to this account
    String host = deviceName(d["host"].as<const char*>());
    if (host != u->host) u->host = host, st.dirty = true;
  }
  int h5 = d["h5"] | -1, d7 = d["d7"] | -1;
  uint32_t h5in = d["h5in"] | 0u, d7in = d["d7in"] | 0u;  // seconds until reset
  if (h5 >= 0) {
    if (u->h5 >= 0 && u->h5 < 80 && h5 >= 80) {
      toast("Usage", u->account + " is at " + String(h5) + "% of its 5 hour limit", SIGNAL);
      alert(Alert::Normal, SIGNAL);
    }
    u->h5 = h5;
  }
  if (d7 >= 0) u->d7 = d7;
  if (h5 >= 0 || d7 >= 0) u->limitsMs = millis() | 1;
  u->test = conn == 0xFFFE;
  if (d["tok"].is<int>() && d["tok"].as<int32_t>() != u->tokens) u->tokens = d["tok"].as<int32_t>(), st.dirty = true;
  if (h5in) u->h5Reset = millis() + min(h5in, 4000000u) * 1000;
  if (d7in) u->d7Reset = millis() + min(d7in, 4000000u) * 1000;
  u->seenMs = millis() | 1;
  if (fresh || h5 >= 0 || d7 >= 0) {  // a bare "still signed in" is not worth a card write
    st.dirty = true;
    storeUsageChanged();
  }
}

static void onAsk(uint16_t conn, JsonDocument& d) {
  raiseAsk(conn, String(d["id"] | ""), d, d["agent"] | "agent", d["tool"] | "", d["hint"] | "");
}

static void onCancel(uint16_t, JsonDocument& d) {
  if (st.ask.active && st.ask.id == String(d["id"] | "")) {
    st.ask.active = false;
    st.dirty = true;
  }
}

static void onStatus(uint16_t conn, JsonDocument&) {
  JsonDocument r;
  r["ack"] = "status";
  r["ok"] = true;
  JsonObject data = r["data"].to<JsonObject>();
  data["name"] = bleName();
  data["sec"] = true;  // the link characteristics require encryption
  data["bat"]["pct"] = batteryPercent();
  data["bat"]["usb"] = charging();
  data["sys"]["up"] = millis() / 1000;
  data["sys"]["heap"] = ESP.getFreeHeap();
  data["pose"] = owlPosture();
  String out;
  serializeJson(r, out);
  bleSend(conn, out);
}

// Parts of the Hardware Buddy protocol that Owly does not have: renaming and character packs. "owner" needs only a yes.
static void answerUnsupported(uint16_t conn, const String& cmd) {
  JsonDocument r;
  r["ack"] = cmd;
  r["ok"] = cmd == "owner";
  r["n"] = 0;
  String out;
  serializeJson(r, out);
  bleSend(conn, out);
}

struct Message {
  const char* cmd;
  void (*take)(uint16_t conn, JsonDocument& d);
};

static const Message MESSAGES[] = {
    {"hello", onHello},
    {"note", onNote},
    {"game", onGame},
    {"actions", onActions},
    {"np", onPlaying},
    {"agent", onAgent},
    {"changes", onChanges},
    {"place", onPlace},
    {"weather", onWeather},
    {"presence", onPresence},
    {"did", onDid},
    {"usage", onUsage},
    {"ask", onAsk},
    {"cancel", onCancel},
    {"status", onStatus},
    {"pc", onComputer},
};

void protocolLine(uint16_t conn, const String& line) {
  JsonDocument d;
  if (deserializeJson(d, line)) return;

  // {"time":[utcEpoch, tzOffsetSeconds]}
  if (d["time"].is<JsonArray>()) {
    uint32_t utc = d["time"][0] | 0u;
    long off = d["time"][1] | 0L;
    if (utc) {
      netTimezone(off);
      if (!st.phone && !cfg.manualTime) setClockEpoch(utc + off);  // an iPhone, when there is one, is the authority
      st.clockFresh = true;
    }
    return;
  }

  if (d["total"].is<int>()) {
    desktopHeartbeat(conn, d);
    return;
  }

  String cmd = d["cmd"] | "";
  if (syncLine(conn, cmd, d)) return;
  for (const Message& m : MESSAGES)
    if (cmd == m.cmd) return m.take(conn, d);
  for (const char* other : {"owner", "name", "unpair", "file", "chunk", "file_end"})
    if (cmd == other) return answerUnsupported(conn, cmd);
  if (cmd.startsWith("char_")) answerUnsupported(conn, cmd);
}

void protocolDecide(bool allow) {
  if (!st.ask.active) return;
  JsonDocument r;
  r["cmd"] = "permission";
  r["id"] = st.ask.id;
  r["decision"] = allow ? "once" : "deny";
  String out;
  serializeJson(r, out);
  bleSend(st.ask.conn, out);
  storeDecision(allow ? "approved" : "denied");
  st.ask.active = false;
  fxDecision(allow);
  if (allow) petEvent(PetEvent::Approved);
  st.dirty = true;
}

void protocolChoose(int option) {
  if (!st.ask.active || option < 0 || option >= st.ask.optionCount) return;
  JsonDocument r;
  r["cmd"] = "permission";
  r["id"] = st.ask.id;
  r["decision"] = "option";
  r["choice"] = option;
  String out;
  serializeJson(r, out);
  bleSend(st.ask.conn, out);
  storeDecision("answered");
  st.ask.active = false;
  fxDecision(true);
  petEvent(PetEvent::Approved);
  st.dirty = true;
}

void protocolLater() {
  if (!st.ask.active) return;
  JsonDocument r;
  r["cmd"] = "busy";
  r["id"] = st.ask.id;
  String out;
  serializeJson(r, out);
  bleSend(st.ask.conn, out);
  skipped = st.ask.id;
  storeDecision("later");
  st.ask.active = false;
  st.dirty = true;
}

void protocolDisconnected(uint16_t conn) {
  if (Actions* sheet = st.deckOf(conn)) sheet->count = 0;
  if (Computer* c = st.pcOf(conn)) *c = Computer();
  mediaForget(conn);
  for (auto& s : st.sessions)
    if (s.used && s.conn == conn) s.used = false;
  if (st.ask.active && st.ask.conn == conn) st.ask.active = false;
  st.dirty = true;
}

void protocolExpire() {
  uint32_t now = millis();
  for (auto& s : st.sessions) {
    uint32_t ttl = s.sid == "desktop" ? DESKTOP_TTL_MS : SESSION_TTL_MS;
    if (s.used && now - s.seenMs > ttl) { s.used = false; st.dirty = true; }
  }
  if (st.ask.active && now - st.ask.sinceMs > 120000) { st.ask.active = false; st.dirty = true; }
}

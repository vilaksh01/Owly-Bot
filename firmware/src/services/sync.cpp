// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/sync.h"

#include <SD.h>

#include "apps/apps.h"
#include "core/lists.h"
#include "core/notes.h"
#include "core/state.h"
#include "core/store.h"
#include "net/ble.h"
#include "script/script.h"

static uint32_t seenTasks = 0, seenNotes = 0, changedAt = 0;  // 0 = nothing to tell

static void send(uint16_t conn, JsonDocument& r) {
  String out;
  serializeJson(r, out);
  bleSend(conn, out);
}

static void done(uint16_t conn, const String& name, bool ok) {
  JsonDocument r;
  r["cmd"] = "md_ok";
  r["name"] = name;
  r["ok"] = ok;
  send(conn, r);
}

// An app from the computer's editor, sent in parts that each fit one message, then run.
static const size_t APP_LIMIT = 24 * 1024;
static std::string app;
static String appName;
static uint16_t appFrom = 0;
static int appNext = 0;

static void answer(uint16_t conn, const String& name, const String& problem) {
  JsonDocument r;
  r["cmd"] = "app_ok";
  r["name"] = name;
  if (problem.length()) r["error"] = problem;
  send(conn, r);
  app.clear();
  appName = "";
}

// Code that will run here is taken only from a paired computer's bridge, or over the USB cable.
static bool mayPush(uint16_t conn) {
  if (conn == 0xFFFE) return true;
  for (auto& device : st.devices)
    if (device.used && device.bridge && device.conn == conn) return true;
  return false;
}

static void appPart(uint16_t conn, JsonDocument& d) {
  String name = d["name"] | "";
  int part = d["part"] | 0, of = d["of"] | 1;
  if (!mayPush(conn)) return;
  if (part == 0) app.clear(), appName = name, appFrom = conn, appNext = 0;
  if (name != appName || conn != appFrom || part != appNext) return answer(conn, name, "A part went missing: save again");
  app += d["text"] | "";
  if (app.size() > APP_LIMIT) return answer(conn, name, "Apps sent this way are limited to 24 KB");
  if (++appNext < of) return;
  if (!name.endsWith(".lua") || name.length() > 63 || name.startsWith(".") || name.indexOf('/') >= 0 ||
      name.indexOf('\\') >= 0)
    return answer(conn, name, "The name must end in .lua");
  String problem = scriptCheck(name, app.c_str(), app.size());
  if (problem.length()) return answer(conn, name, problem);  // the last good one stays
  if (!storeReady()) return answer(conn, name, "No SD card in Owly");
  SD.mkdir("/owly/apps");
  if (!storeWrite("/owly/apps/" + name, app)) return answer(conn, name, "Could not save on the card");
  st.openApp = name;
  answer(conn, name, "");
}

// What came from the computer is not news to send back to it.
static void settled() {
  seenTasks = todoVersion();
  seenNotes = notesVersion();
  if (currentPage() == TODO || currentPage() == NOTES) rebuildPage();
}

bool syncLine(uint16_t conn, const String& cmd, JsonDocument& d) {
  if (cmd == "sync") {
    JsonDocument r;
    r["cmd"] = "sync";
    r["id"] = listsId();
    r["card"] = notesCardId();  // 0: no card, so notes are left alone
    JsonArray tasks = r["tasks"].to<JsonArray>();
    for (int i = 0; i < todoCount(); i++) {
      JsonArray t = tasks.add<JsonArray>();
      t.add(todoText(i));
      t.add(todoDone(i) ? 1 : 0);
      t.add(todoDue(i));
    }
    JsonArray notes = r["notes"].to<JsonArray>();
    for (const NoteFile& n : noteList()) {
      std::string text;
      JsonArray one = notes.add<JsonArray>();
      one.add(n.name);
      if (noteRead(n.name, text)) one.add(textHash(text));
      else one.add(nullptr);  // too long to carry, or unreadable: not to be touched
    }
    send(conn, r);
  } else if (cmd == "md_get") {
    String name = d["name"] | "";
    std::string text;
    JsonDocument r;
    r["cmd"] = "md";
    r["name"] = name;
    if (noteRead(name, text)) r["text"] = text;
    send(conn, r);
  } else if (cmd == "md_put") {
    String name = d["name"] | "";
    bool ok = d["text"].is<const char*>() && noteWrite(name, std::string(d["text"].as<const char*>()));
    done(conn, name, ok);
    if (ok) settled();
  } else if (cmd == "md_del") {
    String name = d["name"] | "";
    bool ok = noteDelete(name);
    done(conn, name, ok);
    if (ok) settled();
  } else if (cmd == "tasks_put") {
    JsonArray list = d["list"].as<JsonArray>();
    if (!list.isNull()) {
      todoClear();
      for (JsonArray t : list) todoAdd(String(t[0] | ""), (t[1] | 0) != 0, t[2] | 0u);
      settled();
    }
    done(conn, "tasks", !list.isNull());
  } else if (cmd == "app") {
    appPart(conn, d);
  } else {
    return false;
  }
  return true;
}

void syncPoll() {
  if (todoVersion() != seenTasks || notesVersion() != seenNotes) {
    seenTasks = todoVersion();
    seenNotes = notesVersion();
    changedAt = millis() | 1;
  }
  if (!changedAt || millis() - changedAt < 1500) return;  // let a burst of taps finish
  changedAt = 0;
  for (auto& device : st.devices)
    if (device.used && device.bridge) bleSend(device.conn, "{\"cmd\":\"dirty\"}");
}

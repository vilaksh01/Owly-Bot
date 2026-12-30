// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/screenshot.h"

#include <Arduino.h>
#include <string.h>
#include <time.h>
#include <vector>

#include "hal/panel.h"
#include "core/look/png.h"
#include "hal/volumes.h"
#include "core/state.h"
#include "core/store.h"
#include "core/look/theme.h"

// The card is written from a copy in internal RAM, as the recorder does: a transfer straight from
// external RAM can be refused when something else is using the flash.
static const size_t BOUNCE = 4096;
struct Sink {
  File file;
  uint8_t* bounce;
  size_t sent = 0;
  bool failed = false;
};

static void write(const uint8_t* data, size_t n, void* user) {
  Sink* s = (Sink*)user;
  for (size_t at = 0; at < n && !s->failed;) {
    size_t part = n - at < BOUNCE ? n - at : BOUNCE;
    memcpy(s->bounce, data + at, part);
    panel::settle();  // the card and the screen share one bus: let the last picture finish first
    if (s->file.write(s->bounce, part) != part) s->failed = true;
    s->sent += part, at += part;
  }
}

static void (*capture)(uint16_t* rgb565) = nullptr;

const char* const SCREENSHOTS = "/Pictures/Screenshots";

static void makeFolder() {
  if (!disk().exists("/Pictures")) disk().mkdir("/Pictures");
  if (!disk().exists(SCREENSHOTS)) disk().mkdir(SCREENSHOTS);
}

// Screenshot_20261222-143005.png as on Android, or Screenshot_3.png before the clock is set.
static String freeName() {
  String base = "Screenshot_";
  if (st.clockSet) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    char text[48];  // roomy: the compiler assumes any int
    snprintf(text, sizeof(text), "%04d%02d%02d-%02d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
    base += text;
    for (int n = 1; n < 10; n++) {
      String name = base + (n > 1 ? "_" + String(n) : String()) + ".png";
      if (!disk().exists(String(SCREENSHOTS) + "/" + name)) return name;
    }
  }
  for (int n = 1; n < 10000; n++) {
    String name = "Screenshot_" + String(n) + ".png";
    if (!disk().exists(String(SCREENSHOTS) + "/" + name)) return name;
  }
  return "Screenshot_0.png";
}

// Older builds kept them in owly/shots as owly-*.png.
static void tidy() {
  if (!storeReady() || !disk().exists("/owly/shots")) return;
  makeFolder();
  File dir = disk().open("/owly/shots");
  std::vector<String> names;
  for (File f = dir ? dir.openNextFile() : File(); f; f = dir.openNextFile()) {
    String name = f.name();
    name = name.substring(name.lastIndexOf('/') + 1);
    if (!f.isDirectory() && name.endsWith(".png")) names.push_back(name);
  }
  dir.close();
  for (const String& name : names) {
    String to = String(SCREENSHOTS) + "/" + (name.startsWith("owly-") ? "Screenshot_" + name.substring(5) : name);
    if (!disk().exists(to)) disk().rename("/owly/shots/" + name, to);
  }
  disk().rmdir("/owly/shots");  // only goes if nothing is left in it
}

void screenshotsBegin(void (*copyScreen)(uint16_t* rgb565)) {
  capture = copyScreen;
  tidy();
}

// What the card holds, read back and checked chunk by chunk: a picture is only "saved" when it is good.
static bool readsBack(const String& path, size_t expect, uint8_t* piece) {
  File f = disk().open(path);
  if (!f) return false;
  PngCheck check;
  size_t total = 0;
  for (size_t n; (n = f.read(piece, BOUNCE)) > 0;) check.feed(piece, n), total += n;
  f.close();
  if (total != expect || !check.ok()) Serial.printf("shot: read back %u of %u bytes, checksums %s\n", (unsigned)total, (unsigned)expect, check.ok() ? "good" : "bad");
  return total == expect && check.ok();
}

String screenshotNow(String& problem) {
  problem = "";
  if (!storeReady()) return problem = "No card", String();
  uint16_t* picture = (uint16_t*)ps_malloc(320 * 240 * 2);
  uint8_t* bounce = (uint8_t*)heap_caps_malloc(BOUNCE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!picture || !bounce) {
    free(picture);
    free(bounce);
    return problem = "Out of memory", String();
  }
  capture(picture);
  tidy();
  makeFolder();
  String name = freeName(), path = String(SCREENSHOTS) + "/" + name;
  bool good = false;
  size_t size = 0;
  for (int attempt = 1; attempt <= 3 && !good; attempt++) {  // a busy card refuses a write now and then
    Sink sink;
    sink.bounce = bounce;
    sink.file = disk().open(path, FILE_WRITE);
    if (!sink.file) {
      problem = "The card refused the file";
      delay(40);
      continue;
    }
    pngWrite(picture, 320, 240, write, &sink);
    sink.file.close();
    good = !sink.failed && readsBack(path, sink.sent, bounce);
    size = sink.sent;
    if (!good) {
      Serial.printf("shot: try %d failed after %u bytes%s, %u KB free\n", attempt, (unsigned)sink.sent,
                    sink.failed ? " (a write was refused)" : " (the file does not read back)", (unsigned)(volumeCard().freeBytes() >> 10));
      disk().remove(path);
      problem = "The card is full or stopped answering";
      delay(40);
    }
  }
  free(picture);
  free(bounce);
  if (!good) return String();
  Serial.printf("shot: %u bytes\n", (unsigned)size);
  problem = "";
  return name;
}

void screenshotPoll() {
  if (!st.shotAt || (int32_t)(millis() - st.shotAt) < 0) return;
  st.shotAt = 0;
  String problem, name = screenshotNow(problem);
  if (name.length()) toast("Screenshot", name, SIGNAL);  // tapping it opens the picture
  else toast("No screenshot", problem, SIGNAL);
}

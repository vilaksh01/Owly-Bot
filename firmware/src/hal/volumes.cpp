// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/volumes.h"

#include <Preferences.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>

#include "core/store.h"

String sizeLabel(uint64_t b, bool binary) {
  char t[16];
  const double kilo = binary ? 1024.0 : 1000.0;
  if (b >= kilo * kilo * kilo) snprintf(t, sizeof t, "%.1f GB", b / (kilo * kilo * kilo));
  else if (b >= kilo * kilo) {
    double mb = b / (kilo * kilo);
    if (mb == (unsigned)mb) snprintf(t, sizeof t, "%u MB", (unsigned)mb);
    else snprintf(t, sizeof t, "%.1f MB", mb);
  } else snprintf(t, sizeof t, "%u KB", (unsigned)(b / kilo));
  return t;
}

// The size of the program. Arduino's own call reads the whole of the program back from flash to check it, which
// takes a second and froze Settings and Files each time they opened. It does not change until the next update, so it
// is asked once for each build (named by the program's own checksum) and kept.
static uint32_t sketchSize() {
  static uint32_t cached = 0;
  if (cached) return cached;
  char build[24] = "";
  esp_ota_get_app_elf_sha256(build, sizeof(build));
  Preferences p;
  p.begin("owly", false);
  if (p.getString("sketchid", "") == build && p.getUInt("sketch", 0)) {
    cached = p.getUInt("sketch", 0);
  } else {
    uint32_t began = millis();
    cached = ESP.getSketchSize();
    p.putString("sketchid", build);
    p.putUInt("sketch", cached);
    Serial.printf("flash: program size read in %u ms (once for each build)\n", (unsigned)(millis() - began));
  }
  p.end();
  return cached;
}

void volumesWarm() { (void)sketchSize(); }

Volume volumeInside() {
  Volume v;
  v.present = true, v.binary = true;
  v.total = ESP.getFlashChipSize();
  const esp_partition_t* running = esp_ota_get_running_partition();
  const esp_partition_t* nvs = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_NVS, nullptr);
  // The other update slot is the same size as the one running; it is kept free for the next version.
  v.parts[v.count++] = {"System", sketchSize()};
  v.parts[v.count++] = {"Settings", nvs ? nvs->size : 0};
  v.parts[v.count++] = {"Reserved", running ? running->size : 0};
  for (int i = 0; i < v.count; i++) v.used += v.parts[i].bytes;
  return v;
}

// What is in the card's own folders is counted a few entries at a time from the main loop, so that no screen ever
// waits for it: counting a folder of many files in one go took about a second, and the lights stopped while it ran.
static const char* const FOLDERS[] = {"/owly/notes", "/owly/apps", "/owly/scripts", "/owly/sounds", "/owly/wallpapers"};
static const int FOLDER_COUNT = sizeof(FOLDERS) / sizeof(*FOLDERS);
static uint64_t found[FOLDER_COUNT], settled[FOLDER_COUNT];  // being counted, and the last complete count
static int stage = FOLDER_COUNT;                              // the folder being counted; FOLDER_COUNT: none
static File scanning;
static uint32_t finishedAt = 0;
static bool counted = false;

static void finishCount() {
  for (int i = 0; i < FOLDER_COUNT; i++) settled[i] = found[i];
  counted = true;
  finishedAt = millis() | 1;
}

void volumesPoll() {
  if (!storeReady()) {
    stage = FOLDER_COUNT, scanning = File(), counted = false, finishedAt = 0;
    return;
  }
  if (stage >= FOLDER_COUNT) {
    if (finishedAt && millis() - finishedAt < 600000) return;  // counted again every ten minutes
    stage = 0;
    for (uint64_t& f : found) f = 0;
  }
  if (!scanning) {
    scanning = SD.open(FOLDERS[stage]);
    if (!scanning || !scanning.isDirectory()) {  // no such folder yet
      scanning = File();
      if (++stage >= FOLDER_COUNT) finishCount();
      return;
    }
  }
  for (int i = 0; i < 6; i++) {
    File f = scanning.openNextFile();
    if (!f) {
      scanning.close();
      scanning = File();
      if (++stage >= FOLDER_COUNT) finishCount();
      return;
    }
    if (!f.isDirectory()) found[stage] += f.size();
    f.close();
  }
}

Volume volumeCard() {
  static Volume cached;
  static uint32_t at = 0;
  static bool had = false;
  bool ready = storeReady();
  if (at && ready == had && millis() - at < 10000) return cached;
  at = millis() | 1;
  had = ready;
  cached = Volume();
  if (!ready) return cached;
  cached.present = true;
  cached.total = SD.totalBytes();
  uint64_t used = SD.usedBytes();  // the card's own free count: quick once it has been read
  uint64_t notes = settled[0], apps = settled[1] + settled[2], media = settled[3] + settled[4];
  uint64_t known = notes + apps + media;
  cached.parts[cached.count++] = {"Voice notes", notes};
  cached.parts[cached.count++] = {"Apps", apps};
  cached.parts[cached.count++] = {"Media", media};
  cached.parts[cached.count++] = {"Other", used > known ? used - known : 0};
  cached.used = used > known ? used : known;
  (void)counted;
  return cached;
}

String volumeSummary() {
  Volume in = volumeInside(), sd = volumeCard();
  String s = "Internal " + String((int)(in.used * 100 / (in.total ? in.total : 1))) + "%";
  if (sd.present) s += ", SD " + String((int)(sd.used * 100 / (sd.total ? sd.total : 1))) + "%";
  return s;
}

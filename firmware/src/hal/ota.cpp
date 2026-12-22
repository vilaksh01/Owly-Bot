// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/ota.h"

#include <M5Unified.h>
#include <SD.h>
#include <Update.h>
#include <esp_ota_ops.h>

#include "hal/power.h"
#include "core/store.h"

// Every Owly build contains this, so another project's firmware is refused.
static const char MARKER[] = "OWLY-FIRMWARE:core2";
static const size_t MARK = sizeof(MARKER) - 1;
static const char* const CARD_FILE = "/owly/update.bin";

static const esp_partition_t* staged = nullptr;
static bool writing = false, waiting = false, marked = false, repaint = false, fromCard = false;
static size_t total = 0, done = 0;
static uint8_t tail[MARK];  // the end of the last piece, so a marker across two pieces is found
static size_t tailLen = 0;
static String problem;

static void progress(bool first) {
  static int shown = -1;
  int percent = total ? (int)min<uint64_t>(100, (uint64_t)done * 100 / total) : (int)(done / 65536);
  if (!first && percent == shown) return;
  shown = percent;
  auto& screen = M5.Display;
  if (first) {
    screen.wakeup();
    screen.setBrightness(120);
    screen.fillScreen(TFT_BLACK);
    screen.setTextDatum(middle_center);
    screen.setFont(&fonts::DejaVu18);
    screen.setTextColor(TFT_WHITE, TFT_BLACK);
    screen.drawString("Receiving update", 160, 90);
    screen.setFont(&fonts::DejaVu12);
    screen.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
    screen.drawString("Do not turn off", 160, 170);
    screen.drawRoundRect(40, 120, 240, 14, 7, TFT_DARKGREY);
    repaint = true;
  }
  if (total) screen.fillRoundRect(42, 122, max(10, percent * 236 / 100), 10, 5, screen.color888(255, 90, 31));
}

static bool fail(const char* why) {
  problem = why;
  updateCancel();
  return false;
}

bool updateStart(size_t expected) {
  updateDiscard();
  problem = "";
  staged = esp_ota_get_next_update_partition(nullptr);
  if (!staged) return fail("This build has no room for updates");
  if (expected > staged->size) return fail("The file is too large");
  if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) return fail("Could not start the update");
  writing = true, marked = false, fromCard = false;
  total = expected, done = 0, tailLen = 0;
  progress(true);
  return true;
}

static void lookForMarker(const uint8_t* data, size_t len) {
  if (marked) return;
  uint8_t seam[2 * MARK];
  size_t head = min(len, MARK);
  memcpy(seam, tail, tailLen);
  memcpy(seam + tailLen, data, head);
  marked = memmem(seam, tailLen + head, MARKER, MARK) || memmem(data, len, MARKER, MARK);
  size_t keep = min(len, MARK - 1);
  memcpy(tail, data + len - keep, keep);
  tailLen = keep;
}

bool updateChunk(const uint8_t* data, size_t len) {
  if (!writing) return false;
  feedLoopWDT();
  lookForMarker(data, len);
  if (Update.write(const_cast<uint8_t*>(data), len) != len) return fail("Not an ESP32 firmware file");
  done += len;
  progress(false);
  return true;
}

bool updateFinish() {
  if (!writing) return false;
  if (!marked) return fail("That file is not Owly firmware");
  writing = false;
  if (!Update.end(true)) return fail("The file is damaged or incomplete");
  // Ending an update also selects it for the next start. Take that back until you say yes.
  esp_ota_set_boot_partition(esp_ota_get_running_partition());
  esp_ota_mark_app_valid_cancel_rollback();
  waiting = true;
  return true;
}

void updateCancel() {
  if (writing) Update.abort();
  writing = false;
}

const String& updateProblem() { return problem; }

bool updateOnCard() { return storeReady() && SD.exists(CARD_FILE); }

void updateFromCard() {
  File f = SD.open(CARD_FILE);
  if (!f) return;
  if (updateStart(f.size())) {
    uint8_t* buffer = (uint8_t*)malloc(2048);  // only while an update is read from the card
    size_t n;
    while (buffer && (n = f.read(buffer, 2048)) > 0)
      if (!updateChunk(buffer, n)) break;
    free(buffer);
    if (writing) fromCard = updateFinish();
  }
  f.close();
}

bool updateWaiting() { return waiting; }

void updateInstall() {
  if (!waiting || esp_ota_set_boot_partition(staged) != ESP_OK) return;
  if (fromCard) {  // once is enough
    SD.remove("/owly/update.installed");
    SD.rename(CARD_FILE, "/owly/update.installed");
  }
  powerOffNow(true);
}

void updateDiscard() { waiting = false; }

bool updateRepaint() {
  bool was = repaint;
  repaint = false;
  return was;
}

// Only a version that is on trial needs this. Marking at any other time would also approve an
// update that has been selected but never run.
void updateConfirm() {
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
      state == ESP_OTA_IMG_PENDING_VERIFY)
    esp_ota_mark_app_valid_cancel_rollback();
}

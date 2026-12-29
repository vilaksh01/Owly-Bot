// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/ota.h"

#include <M5Unified.h>
#include <SD.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <mbedtls/ecdsa.h>
#include <mbedtls/sha256.h>

#include "core/release_key.h"
#include "core/store.h"
#include "core/update_seal.h"
#include "core/version.h"
#include "hal/power.h"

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
static UpdateSeal seal;
static mbedtls_sha256_context sum;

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
  seal.start();
  mbedtls_sha256_init(&sum);
  mbedtls_sha256_starts_ret(&sum, 0);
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

// The arithmetic wants more stack than the main loop has to spare, so it runs on one of its own.
struct SealCheck {
  const uint8_t *hash, *signature;
  bool good;
  uint32_t room;
  SemaphoreHandle_t done;
};

static void checkSeal(void* p) {
  auto& c = *(SealCheck*)p;
  mbedtls_ecp_group group;
  mbedtls_ecp_point key;
  mbedtls_mpi r, s;
  mbedtls_ecp_group_init(&group);
  mbedtls_ecp_point_init(&key);
  mbedtls_mpi_init(&r);
  mbedtls_mpi_init(&s);
  c.good = mbedtls_ecp_group_load(&group, MBEDTLS_ECP_DP_SECP256R1) == 0 &&
           mbedtls_mpi_read_binary(&key.X, RELEASE_KEY, 32) == 0 &&
           mbedtls_mpi_read_binary(&key.Y, RELEASE_KEY + 32, 32) == 0 && mbedtls_mpi_lset(&key.Z, 1) == 0 &&
           mbedtls_ecp_check_pubkey(&group, &key) == 0 && mbedtls_mpi_read_binary(&r, c.signature, 32) == 0 &&
           mbedtls_mpi_read_binary(&s, c.signature + 32, 32) == 0 &&
           mbedtls_ecdsa_verify(&group, c.hash, 32, &key, &r, &s) == 0;
  mbedtls_mpi_free(&s);
  mbedtls_mpi_free(&r);
  mbedtls_ecp_point_free(&key);
  mbedtls_ecp_group_free(&group);
  c.room = uxTaskGetStackHighWaterMark(nullptr);
  xSemaphoreGive(c.done);
  vTaskDelete(nullptr);
}

static bool sealIsOurs(const uint8_t* hash, const uint8_t* signature, uint32_t* room = nullptr) {
  SealCheck c = {hash, signature, false, 0, xSemaphoreCreateBinary()};
  if (!c.done) return false;
  if (xTaskCreatePinnedToCore(checkSeal, "seal", 6144, &c, 1, nullptr, 1) == pdPASS) xSemaphoreTake(c.done, portMAX_DELAY);
  vSemaphoreDelete(c.done);
  if (room) *room = c.room;
  return c.good;
}

static bool keepProgram(const uint8_t* data, size_t len) {
  lookForMarker(data, len);
  mbedtls_sha256_update_ret(&sum, data, len);
  return Update.write(const_cast<uint8_t*>(data), len) == len;
}

bool updateChunk(const uint8_t* data, size_t len) {
  if (!writing) return false;
  feedLoopWDT();
  if (!seal.feed(data, len, keepProgram)) return fail("Not an ESP32 firmware file");
  done += len;
  progress(false);
  return true;
}

bool updateFinish() {
  if (!writing) return false;
  bool sealed;
  if (!seal.finish(keepProgram, sealed)) return fail("The file is damaged or incomplete");
  if (!marked) return fail("That file is not Owly firmware");
  uint8_t hash[32];
  mbedtls_sha256_finish_ret(&sum, hash);
  if (sealed && !sealIsOurs(hash, seal.signature())) return fail("The file was changed, or is not from Owly");
  if (!sealed && OWLY_OFFICIAL) return fail("Not an official Owly update");
  mbedtls_sha256_free(&sum);
  writing = false;
  if (!Update.end(true)) return fail("The file is damaged or incomplete");
  // Ending an update also selects it for the next start. Take that back until you say yes.
  esp_ota_set_boot_partition(esp_ota_get_running_partition());
  esp_ota_mark_app_valid_cancel_rollback();
  waiting = true;
  return true;
}

void updateCancel() {
  if (writing) {
    Update.abort();
    mbedtls_sha256_free(&sum);
  }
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

void updateSelfCheck() {
  static const char MESSAGE[] = "Owly checks its own seal";  // sealed with the release key by tools/sign_firmware.py
  static const uint8_t SIGNATURE[64] = {
    0x6A, 0x51, 0xA9, 0xF1, 0x22, 0x0A, 0x74, 0xD7, 0xBA, 0xF6, 0x98, 0x0B, 0x13, 0x76, 0x73, 0xAC,
    0xAD, 0x39, 0x7F, 0x91, 0xC3, 0xD7, 0x0E, 0x7E, 0x20, 0xF2, 0x8C, 0x89, 0x0E, 0x0B, 0xC1, 0x5B,
    0x93, 0x34, 0x9C, 0x40, 0x44, 0xCD, 0xF0, 0xAB, 0xFA, 0x3E, 0x59, 0xCC, 0x3F, 0x57, 0xD3, 0x61,
    0xF0, 0xCD, 0xD9, 0xBF, 0x70, 0xDC, 0xA9, 0x91, 0x7A, 0x8E, 0xDF, 0x60, 0x36, 0x7E, 0xD7, 0x1B};
  uint8_t hash[32], wrong[64];
  mbedtls_sha256_ret((const uint8_t*)MESSAGE, sizeof(MESSAGE) - 1, hash, 0);
  memcpy(wrong, SIGNATURE, sizeof(wrong));
  wrong[63] ^= 1;
  uint32_t room = 0, began = millis();
  bool right = sealIsOurs(hash, SIGNATURE, &room);
  uint32_t took = millis() - began;
  bool forged = sealIsOurs(hash, wrong);
  hash[0] ^= 1;
  bool changed = sealIsOurs(hash, SIGNATURE);
  Serial.printf("seal: %s, right %d, forged %d, changed %d, %u ms, %u bytes of stack never used\n",
                right && !forged && !changed ? "ok" : "BROKEN", right, forged, changed, (unsigned)took, (unsigned)room);
}

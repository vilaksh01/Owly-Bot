// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/recorder.h"

#include <M5Unified.h>
#include <atomic>
#include <time.h>

#include "hal/fx.h"
#include "core/state.h"
#include "core/store.h"
#include "hal/power.h"

static const uint32_t RATE = 16000;
static const size_t CHUNK = 512;                 // 32 ms
static const uint32_t RING = 256 * 1024;         // samples: 16 seconds of slack in PSRAM
static const uint32_t MAX_BYTES = 2000000000UL;  // about 17 hours in one note

static int16_t* ring = nullptr;
// Shared with the capture task on the other core. Atomics, not volatile: publishing head must also
// publish the samples written before it.
static std::atomic<uint32_t> head{0}, tail{0};  // samples ever written / saved
static std::atomic<bool> running{false}, taskAlive{false}, paused{false};
static std::atomic<uint8_t> level{0};
static File file;
static uint32_t written = 0, lastPatch = 0;
static const char* error = "";
static String notePath;
static int failures = 0;

const char* recError() { return error; }
bool recActive() { return running; }
bool recPaused() { return paused; }
uint8_t recLevel() { return paused ? 0 : level.load(); }
uint32_t recMillis() { return head / (RATE / 1000); }
uint32_t wavMillis(uint32_t fileSize) { return fileSize > 44 ? (fileSize - 44) / (RATE * 2 / 1000) : 0; }

// Internal RAM is scarce (Wi-Fi needs it), so the capture buffers exist only while recording, in external RAM.
static void capture(void*) {
  typedef int16_t Chunks[CHUNK];
  Chunks* chunks = (Chunks*)heap_caps_malloc(4 * sizeof(Chunks), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  uint32_t queued = 0;
  if (!chunks) {
    error = "Out of memory";
    running = false;
  }
  while (running) {
    if (!M5.Mic.record(chunks[queued % 4], CHUNK, RATE)) {  // waits while two are queued
      vTaskDelay(2);
      continue;
    }
    if (++queued < 3) continue;
    const int16_t* done = chunks[(queued - 3) % 4];  // this one is now full
    if (paused || RING - (head - tail) < CHUNK) continue;
    int peak = 0;
    uint32_t at = head % RING;
    for (size_t i = 0; i < CHUNK; i++) {
      int v = max(-32768, min(32767, done[i] * 2));
      ring[at] = v;
      at = at + 1 == RING ? 0 : at + 1;
      peak = max(peak, abs(v));
    }
    level = min(255, peak >> 6);
    head += CHUNK;
  }
  while (M5.Mic.isRecording()) vTaskDelay(1);
  free(chunks);
  taskAlive = false;
  vTaskDelete(nullptr);
}

static void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; i++) p[i] = v >> (8 * i);
}

static void writeHeader() {
  uint8_t h[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 1, 0,
                   0,   0,   0,   0,   0, 0, 0, 0, 2,   0,   16,  0,   'd', 'a', 't', 'a', 0,  0, 0, 0};
  put32(h + 4, 36 + written);
  put32(h + 24, RATE);
  put32(h + 28, RATE * 2);
  put32(h + 40, written);
  file.seek(0);
  file.write(h, sizeof(h));
  file.seek(44 + written);
}

static String newName() {
  if (st.clockSet) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    char s[40];
    strftime(s, sizeof(s), "/owly/notes/%Y-%m-%d_%H-%M-%S.wav", &t);
    return s;
  }
  for (int i = 1; i < 1000; i++) {
    char s[32];
    snprintf(s, sizeof(s), "/owly/notes/note-%03d.wav", i);
    if (!disk().exists(s)) return s;
  }
  return "/owly/notes/note.wav";
}

bool recStart() {
  if (running) return true;
  if (!storeReady()) {
    error = "Insert an SD card";
    return false;
  }
  playStop();
  if (!ring) ring = (int16_t*)ps_malloc(RING * sizeof(int16_t));
  if (!ring) {
    error = "Out of memory";
    return false;
  }
  if (!disk().exists("/owly/notes")) disk().mkdir("/owly/notes");
  notePath = newName();
  file = disk().open(notePath, FILE_WRITE);
  if (!file) {
    error = "The card refused the file";
    return false;
  }
  head = tail = written = 0;
  failures = 0;
  writeHeader();
  fxHoldAudio(true);  // the speaker and microphone share wires
  if (!M5.Mic.begin()) {
    fxHoldAudio(false);
    file.close();
    error = "No microphone";
    return false;
  }
  paused = false;
  running = taskAlive = true;
  lastPatch = millis();
  if (xTaskCreatePinnedToCore(capture, "rec", 4096, nullptr, 4, nullptr, 0) != pdPASS) {
    running = taskAlive = false;  // no memory for a task: say so rather than wait for one
    M5.Mic.end();
    fxHoldAudio(false);
    file.close();
    error = "Out of memory";
    return false;
  }
  return true;
}

// Move what the task captured onto the card. The copy buffer is internal RAM, kept only while a note is being saved.
static uint8_t* block = nullptr;

static void drain(int blocks) {
  if (!block) block = (uint8_t*)heap_caps_malloc(4096, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  if (!block) return;
  while (blocks-- > 0 && head != tail) {
    uint32_t at = tail % RING;
    uint32_t n = min<uint32_t>(min<uint32_t>(head - tail, 2048), RING - at);
    // The card gets a copy from internal memory: it must not wait on the PSRAM mid-transfer.
    memcpy(block, ring + at, n * 2);
    size_t done = file.write(block, n * 2);
    if (done != n * 2) {
      Serial.printf("rec: card write failed (%u of %u at %u)\n", (unsigned)done, (unsigned)(n * 2), (unsigned)written);
      // A busy card refuses now and then. Reopen where we were; the ring keeps capturing.
      file.close();
      file = disk().open(notePath, "r+");
      if (file) file.seek(44 + written);
      if (!file || ++failures > 5) {
        error = "The card stopped answering";
        toast("Recording stopped", error, 0xF0342B);
        running = false;
      }
      return;
    }
    failures = 0;
    tail += n;
    written += n * 2;
  }
}

static void finish() {
  uint32_t until = millis() + 500;
  while (taskAlive && (int32_t)(until - millis()) > 0) delay(2);
  M5.Mic.end();
  drain(1000);
  writeHeader();
  file.close();
  free(block);
  block = nullptr;
  fxHoldAudio(false);
  level = 0;
}

void recStop() {
  if (!running) return;
  running = false;
  finish();
}

void recTogglePause() {
  if (running) paused = !paused;
}

// ---------------------------------------------------------------- playback
static File sound;
static int16_t* buffers[3];
static const size_t PLAY_SAMPLES = 4096;
static bool playing = false, pausedPlay = false;
static uint32_t dataStart = 0, dataBytes = 0, playRate = RATE;
static bool stereo = false;
static int next = 0;
static String path;

bool playActive() { return playing; }
bool playPaused() { return pausedPlay; }
uint32_t playTotalMillis() { return playing ? (uint64_t)dataBytes * 1000 / (playRate * (stereo ? 4 : 2)) : 0; }
float playProgress() {
  if (!playing || !dataBytes) return 0;
  return fminf(1.0f, (float)(sound.position() - dataStart) / dataBytes);
}

static uint32_t read32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

bool playStart(const String& file_) {
  if (running) return false;
  playStop();
  sound = disk().open(file_);
  uint8_t h[12];
  if (!sound || sound.read(h, 12) != 12 || memcmp(h, "RIFF", 4)) return false;
  bool format = false;
  dataBytes = 0;
  uint8_t c[8];
  while (sound.read(c, 8) == 8) {  // walk the chunks to the sound itself
    uint32_t n = read32(c + 4), at = sound.position();
    if (!memcmp(c, "fmt ", 4)) {
      uint8_t f[16];
      if (sound.read(f, 16) != 16 || f[0] != 1 || f[14] != 16) return false;  // 16-bit PCM only
      stereo = f[2] == 2;
      playRate = read32(f + 4);
      format = true;
    } else if (!memcmp(c, "data", 4)) {
      dataStart = at;
      dataBytes = min<uint32_t>(n, sound.size() - at);
      break;
    }
    sound.seek(at + n + (n & 1));
  }
  if (!format || !dataBytes) return false;
  sound.seek(dataStart);
  for (auto& b : buffers) {
    if (!b) b = (int16_t*)ps_malloc(PLAY_SAMPLES * sizeof(int16_t));
    if (!b) return false;
  }
  fxHoldAudio(true);
  M5.Speaker.begin();
  M5.Speaker.setVolume(230);
  path = file_;
  playing = true;
  pausedPlay = false;
  return true;
}

void playStop() {
  if (!playing) return;
  M5.Speaker.stop();
  sound.close();
  playing = false;
  fxHoldAudio(false);
}

void playTogglePause() {
  if (!playing) return;
  pausedPlay = !pausedPlay;
  if (pausedPlay) {  // drop what is queued and step back to it
    M5.Speaker.stop(0);
    uint32_t back = PLAY_SAMPLES * 2 * 2, at = sound.position();
    sound.seek(at > dataStart + back ? at - back : dataStart);
  }
}

static void feed() {
  while (M5.Speaker.isPlaying(0) < 2) {
    uint32_t left = dataStart + dataBytes - sound.position();
    if (!left) {
      if (!M5.Speaker.isPlaying(0)) playStop();
      return;
    }
    int16_t* b = buffers[next];
    next = (next + 1) % 3;
    int got = sound.read((uint8_t*)b, min<uint32_t>(left, PLAY_SAMPLES * 2));
    if (got <= 0) {
      playStop();
      return;
    }
    M5.Speaker.playRaw(b, got / 2, playRate, stereo, 1, 0, false);
  }
}

void recorderPoll() {
  if (playing && !pausedPlay) feed();
  if (!file) return;
  if (!running) {  // stopped by a write error
    finish();
    return;
  }
  drain(12);
  bool flat = batteryPercent() <= 3 && M5.Power.getVBUSVoltage() < 4500;
  if (written > MAX_BYTES || flat) {
    recStop();
    toast("Recording saved", flat ? "Battery is nearly empty" : "Length limit reached", 0xF08A0A);
    return;
  }
  if (millis() - lastPatch > 5000) {  // a power cut now leaves a note you can still play
    lastPatch = millis();
    writeHeader();
    file.flush();
  }
}

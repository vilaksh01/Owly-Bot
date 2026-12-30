// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/beat.h"

#include <M5Unified.h>

#include "core/music/beat.h"

static const size_t CHUNK = 512;  // 32 ms; two are queued while a third is looked at
static BeatFinder finder;
typedef int16_t Chunk[CHUNK];
static Chunk* chunks = nullptr;  // only while listening, and in external RAM: internal RAM is for Wi-Fi
static uint32_t queued = 0, beatAt = 0, resumeAt = 0;
static float tempo = 0;
static bool open = false, wantedLast = false;
static uint32_t refused = 0;

static void close() {
  if (!open) return;
  M5.Mic.end();
  free(chunks);
  chunks = nullptr;
  open = false;
  beatAt = 0;
}

bool beatListening() { return open; }

void beatYield() {
  close();
  resumeAt = millis() + 2500;  // the amplifier closes after 1.5 s of quiet; the microphone waits for it
}

void beatPoll(bool wanted) {
  uint32_t now = millis();
  wantedLast = wanted;
  if (!wanted) {
    close();
    return;
  }
  if (!open) {
    if ((int32_t)(now - resumeAt) < 0) return;
    chunks = (Chunk*)heap_caps_malloc(4 * sizeof(Chunk), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!chunks || !M5.Mic.begin()) {
      free(chunks);
      chunks = nullptr;
      resumeAt = now + 3000;  // the speaker still has the wires: try again soon
      refused++;
      return;
    }
    open = true;
    queued = 0;
    tempo = 0;
    finder.reset();
  }
  if (!M5.Mic.record(chunks[queued % 4], CHUNK, BeatFinder::RATE)) return;  // two are still waiting
  if (++queued < 3) return;
  if (finder.feed(chunks[(queued - 3) % 4], CHUNK)) beatAt = now;
  tempo = finder.bpm();
}

float beatPulse(uint32_t now, uint32_t late) {
  if (!open || !beatAt || now - beatAt > 4000) return -1;
  float age = (float)(now - beatAt);
  if (tempo > 0) {
    float every = 60000.0f / tempo;
    if (age > every * 1.1f) age = fmodf(age, every);  // a beat that was missed is still kept in time
  }
  age -= late;
  return age < 0 ? 0 : expf(-age / 120.0f);
}

void beatBands(float& bass, float& treble, float& loud) {
  bool on = open && beatAt;
  bass = on ? finder.bass() : 0, treble = on ? finder.treble() : 0, loud = on ? finder.loud() : 0;
}

void beatReport(Print& out) {
  int32_t wait = (int32_t)(resumeAt - millis());
  out.printf("beat: listening=%d level=%d bpm=%.0f pulse=%.2f wanted=%d wait=%dms refused=%u\n", open, finder.level(), tempo,
             beatPulse(millis()), wantedLast, wait > 0 ? (int)wait : 0, (unsigned)refused);
}

bool micAnswers() {
  bool started = M5.Mic.begin();
  M5.Mic.end();
  return started;
}

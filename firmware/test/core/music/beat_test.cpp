// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/music/beat.h"

#include <math.h>

#include "test/check.h"

// Sixteen kHz of a kick drum every `bpm`, a hi-hat between, and some noise: loudness of the kick is `amp`.
static int drumBeats(float bpm, float seconds, float amp, float noise, float* tempo, bool hats = true) {
  BeatFinder f;
  int beats = 0, n = (int)(seconds * 16000), every = (int)(16000 * 60 / bpm);
  unsigned seed = 12345;
  int16_t chunk[512];
  for (int i = 0; i < n; i += 512) {
    for (int k = 0; k < 512; k++) {
      int at = (i + k) % every, t = i + k;
      float since = at / 16000.0f, v = 0;
      v += amp * sinf(6.2832f * 60 * since) * expf(-since * 25);  // thump: 60 Hz, gone in 100 ms
      if (hats && at > every / 2 && at < every / 2 + 160) v += amp * 0.2f * ((seed = seed * 1103515245u + 12345u) >> 16 & 255) / 128.0f - amp * 0.2f;
      v += noise * (((seed = seed * 1103515245u + 12345u) >> 16 & 1023) / 512.0f - 1);
      chunk[k] = (int16_t)(t < 0 ? 0 : v);
    }
    beats += f.feed(chunk, 512);
  }
  if (tempo) *tempo = f.bpm();
  return beats;
}

// Four seconds of one sound, then what the finder says it is made of.
static void soundMakeup(bool low, float amp, float* bass, float* treble, float* loud) {
  BeatFinder f;
  unsigned seed = 7;
  int16_t chunk[512];
  for (int i = 0; i < 4 * 16000; i += 512) {
    for (int k = 0; k < 512; k++) {
      float v = low ? amp * sinf(6.2832f * 70 * (i + k) / 16000.0f) : amp * (((seed = seed * 1103515245u + 12345u) >> 16 & 1023) / 512.0f - 1);
      chunk[k] = (int16_t)v;
    }
    f.feed(chunk, 512);
  }
  *bass = f.bass(), *treble = f.treble(), *loud = f.loud();
}

TEST(beatFinder) {
  float bass, treble, loud;
  soundMakeup(true, 8000, &bass, &treble, &loud);  // a deep note is bass
  CHECK(bass > 0.6f && treble < 0.3f && loud > 0.6f);
  soundMakeup(false, 8000, &bass, &treble, &loud);  // hiss is treble
  CHECK(treble > 0.6f && bass < 0.3f);
  soundMakeup(true, 20, &bass, &treble, &loud);  // room noise is neither
  CHECK(bass == 0 && treble == 0 && loud == 0);
  float bpm = 0;
  int beats = drumBeats(120, 20, 9000, 300, &bpm);  // 40 kicks in twenty seconds
  CHECK(beats >= 36 && beats <= 44);
  CHECK(bpm > 115 && bpm < 125);
  beats = drumBeats(96, 20, 4000, 200, &bpm);  // slower, and quieter
  CHECK(beats >= 28 && beats <= 36);
  CHECK(bpm > 92 && bpm < 100);
  CHECK(drumBeats(120, 20, 9000, 300, &bpm, false) >= 36);  // with no hi-hat, the same
  CHECK(drumBeats(120, 20, 0, 300, &bpm) <= 2);  // only room noise
  CHECK(drumBeats(120, 20, 0, 0, &bpm) == 0 && bpm == 0);  // silence
  CHECK(drumBeats(120, 20, 40, 10, &bpm) == 0);  // a kick too faint to be music
  BeatFinder tone;  // a steady note has no beat, and a note held a long time keeps none
  int16_t chunk[512];
  int found = 0;
  for (int i = 0; i < 40; i++) {
    for (int k = 0; k < 512; k++) chunk[k] = (int16_t)(6000 * sinf(6.2832f * 440 * (i * 512 + k) / 16000.0f));
    found += tone.feed(chunk, 512);
  }
  CHECK(found <= 1 && tone.bpm() == 0 && !tone.quiet() && tone.level() > 20);
  tone.reset();
  CHECK(tone.quiet() && tone.level() == 0);
  int16_t odd[7] = {1, -1, 5, -5, 9, -9, 3};  // a few samples, an uneven number, nothing at all
  tone.feed(odd, 7);
  tone.feed(odd, 0);
  CHECK(!tone.feed(nullptr, 0));
}

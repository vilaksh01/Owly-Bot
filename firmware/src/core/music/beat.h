// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Finds the beat in microphone samples, cheaply: one pass, two bands, one number per 16 ms.
// Only a few running averages are kept, so the sound itself can never be recovered from it.
// No hardware here, so it is tested on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>

class BeatFinder {
 public:
  static const int RATE = 16000;  // samples a second
  static const int FRAME = 256;   // 16 ms

  // Any number of samples. Returns true if a beat began in them.
  bool feed(const int16_t* pcm, size_t count);
  float bpm() const;        // 0 until the beats keep a steady time
  uint8_t level() const;    // how loud the room is, 0 to 255
  bool quiet() const;       // room noise only: nothing to follow
  // What the sound is made of, each 0 to 1 against the loudest of the last several seconds, so they do
  // not depend on the volume: the low part (drums, bass), the high part (voices, cymbals), and the two together.
  float bass() const { return bass_; }
  float treble() const { return treble_; }
  float loud() const { return loud_; }
  void reset();

 private:
  bool frame();
  float dc_ = 0, low_ = 0, eLow_ = 0, eHigh_ = 0;
  int fill_ = 0;
  float prevLow_ = 0, prevHigh_ = 0, level_ = 0, mean_ = 0, dev_ = 0;
  float peak_ = 0, bass_ = 0, treble_ = 0, loud_ = 0;
  uint32_t frames_ = 0, last_ = 0;
  uint16_t gaps_[8] = {};  // frames between beats, newest last
  int gapCount_ = 0;
};

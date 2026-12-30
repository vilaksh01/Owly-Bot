// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/music/beat.h"

#include <math.h>

namespace {
const float LOW_PASS = 0.1f;   // one pole: bass below about 270 Hz, where drums are
const float DC_TRACK = 0.004f; // follows the microphone's offset so it can be taken out
const float QUIET = 40;        // louder than this (of 32768) and there is something to follow
const uint32_t REFRACTORY = 16;  // frames: no two beats within 256 ms
const float RISE = 0.3f;       // a beat is at least this much louder than what came just before
}  // namespace

void BeatFinder::reset() { *this = BeatFinder(); }

bool BeatFinder::feed(const int16_t* pcm, size_t count) {
  bool beat = false;
  for (size_t i = 0; i < count; i++) {
    float x = pcm[i];
    dc_ += (x - dc_) * DC_TRACK;
    float v = x - dc_;
    low_ += (v - low_) * LOW_PASS;
    float high = v - low_;
    eLow_ += low_ * low_;
    eHigh_ += high * high;
    if (++fill_ == FRAME) beat |= frame();
  }
  return beat;
}

bool BeatFinder::frame() {
  float low = sqrtf(eLow_ / FRAME), high = sqrtf(eHigh_ / FRAME);
  fill_ = 0, eLow_ = eHigh_ = 0;
  frames_++;
  level_ += (low + high - level_) * 0.03f;
  float up = (low > prevLow_ ? low - prevLow_ : 0) + 0.5f * (high > prevHigh_ ? high - prevHigh_ : 0);
  prevLow_ = low, prevHigh_ = high;
  peak_ = low + high > peak_ * 0.9985f ? low + high : peak_ * 0.9985f;  // forgets the loudest moment over some seconds
  float scale = quiet() ? 0 : 1 / (peak_ + 1);
  bass_ += (low * scale - bass_) * 0.35f;
  treble_ += (high * scale - treble_) * 0.35f;
  loud_ += ((low + high) * scale - loud_) * 0.15f;
  float novelty = up / (level_ + 20);  // relative, so the volume does not matter
  float need = mean_ + 3 * dev_;
  if (need < RISE) need = RISE;
  mean_ += (novelty - mean_) * 0.04f;
  dev_ += (fabsf(novelty - mean_) - dev_) * 0.04f;
  if (novelty <= need || quiet() || frames_ - last_ < REFRACTORY) return false;
  uint32_t gap = frames_ - last_;
  if (gap < 125 && last_) {  // within two seconds: part of the same tune
    if (gapCount_ == 8)
      for (int k = 1; k < 8; k++) gaps_[k - 1] = gaps_[k];
    else
      gapCount_++;
    gaps_[gapCount_ - 1] = gap;
  } else {
    gapCount_ = 0;
  }
  last_ = frames_;
  return true;
}

bool BeatFinder::quiet() const { return level_ < QUIET; }

uint8_t BeatFinder::level() const { return level_ > 2040 ? 255 : (uint8_t)(level_ / 8); }

// The middle gap, if most gaps are close to it; folded into 90 to 180 beats a minute.
float BeatFinder::bpm() const {
  if (gapCount_ < 4) return 0;
  uint16_t sorted[8];
  for (int i = 0; i < gapCount_; i++) sorted[i] = gaps_[i];
  for (int i = 1; i < gapCount_; i++)
    for (int k = i; k > 0 && sorted[k - 1] > sorted[k]; k--) {
      uint16_t t = sorted[k];
      sorted[k] = sorted[k - 1], sorted[k - 1] = t;
    }
  float middle = sorted[gapCount_ / 2];
  int near = 0;
  for (int i = 0; i < gapCount_; i++) near += fabsf(gaps_[i] - middle) <= middle * 0.15f;
  if (near * 10 < gapCount_ * 6) return 0;
  float ms = middle * 1000.0f * FRAME / RATE;
  while (ms > 670) ms /= 2;
  while (ms < 333) ms *= 2;
  return 60000.0f / ms;
}

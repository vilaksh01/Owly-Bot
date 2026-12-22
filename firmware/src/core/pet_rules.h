// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The owl as a pet: how it gets hungry, what it can wear and how each thing is earned.
// No hardware here, so it can be tested on a computer.
#pragma once
#include <stdint.h>

enum Wear : uint8_t {
  WEAR_NONE, WEAR_CAP, WEAR_BOW, WEAR_GLASSES, WEAR_FLOWER, WEAR_SCARF, WEAR_PARTY, WEAR_PHONES, WEAR_CROWN, WEARS
};

inline const char* wearName(int w) {
  static const char* const NAMES[WEARS] = {"Nothing", "Cap",       "Bow tie",    "Glasses", "Flower",
                                           "Scarf",   "Party hat", "Headphones", "Crown"};
  return NAMES[w >= 0 && w < WEARS ? w : 0];
}

// Some come with using Owly (its level), some only from meeting other owls.
struct Earned {
  uint8_t level, met;
};
inline Earned wearNeeds(int w) {
  static const Earned NEEDS[WEARS] = {{1, 0}, {1, 0}, {2, 0}, {3, 0}, {1, 1}, {4, 0}, {1, 3}, {6, 0}, {1, 10}};
  return NEEDS[w >= 0 && w < WEARS ? w : 0];
}
inline bool wearUnlocked(int w, int level, int met) {
  return w >= 0 && w < WEARS && level >= wearNeeds(w).level && met >= wearNeeds(w).met;
}
// The next thing you have, after this one; past the last it is nothing again.
inline int wearNext(int w, int level, int met) {
  for (int next = w + 1; next < WEARS; next++)
    if (wearUnlocked(next, level, met)) return next;
  return WEAR_NONE;
}
// The first thing still to earn, or WEARS when there is nothing left.
inline int wearLocked(int level, int met) {
  for (int w = 0; w < WEARS; w++)
    if (!wearUnlocked(w, level, met)) return w;
  return WEARS;
}

// A full owl is empty in about 17 hours: a snack or two a day keeps it happy.
const uint32_t HUNGER_SECONDS = 600;  // per point
struct Food {
  uint32_t at = 0;     // when it was last fed, seconds since 1970; 0: never
  uint8_t full = 100;  // how full it was then
};
inline int fullness(const Food& f, uint32_t now) {
  if (!f.at || now < f.at) return f.full;  // no clock: it does not get hungry
  uint32_t gone = (now - f.at) / HUNGER_SECONDS;
  return gone >= f.full ? 0 : f.full - (int)gone;
}
inline void feed(Food& f, uint32_t now) {
  int full = fullness(f, now) + 30;
  f.full = (uint8_t)(full > 100 ? 100 : full);
  f.at = now;
}

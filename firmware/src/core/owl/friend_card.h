// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What one Owly tells the others nearby. It is 16 bytes, sent as a Bluetooth service UUID:
// "OWL", colour theme and waves in one byte, a number for the unit, what the owl wears, and
// its name.
// Nothing about the person. No hardware here, so it can be tested on a computer.
#pragma once
#include <stdint.h>
#include <string.h>

const int OWL_NAME_MAX = 10;

struct OwlCard {
  char name[OWL_NAME_MAX + 1];
  uint8_t skin;  // 0-15
  uint8_t wave;  // 0-15, goes up with each wave
  uint8_t id;    // tells two owls of the same name apart
  uint8_t wear;  // see pet_rules.h
};

// What an owl is called until its owner says otherwise. `unit` is any number fixed to it.
inline const char* owlDefaultName(uint32_t unit) {
  static const char* const NAMES[] = {
      "Molly-owl", "Growly-owl", "Pip-owl",    "Mochi-owl",  "Hazel-owl",  "Nutmeg-owl", "Pebble-owl", "Waffle-owl",
      "Noodle-owl", "Sprout-owl", "Clover-owl", "Maple-owl",  "Toffee-owl", "Marble-owl", "Willow-owl", "Pickle-owl",
      "Cosmo-owl", "Luna-owl",   "Ziggy-owl",  "Olive-owl",  "Fig-owl",    "Poppy-owl",  "Moss-owl",   "Sunny-owl",
      "Biddy-owl", "Rusty-owl",  "Pixel-owl",  "Ember-owl",  "Misty-owl",  "Cocoa-owl",  "Kiwi-owl",   "Dotty-owl"};
  return NAMES[unit % (sizeof(NAMES) / sizeof(NAMES[0]))];
}

inline void cardWrite(const OwlCard& card, uint8_t out[16]) {
  memcpy(out, "OWL", 3);
  out[3] = (uint8_t)(card.skin << 4 | (card.wave & 15));
  out[4] = card.id;
  out[5] = card.wear;
  memset(out + 6, 0, OWL_NAME_MAX);
  for (int i = 0; i < OWL_NAME_MAX && card.name[i]; i++) out[6 + i] = (uint8_t)card.name[i];
}

// False for anything that is not one. The name comes from a stranger, so only printable
// ASCII gets through.
inline bool cardRead(const uint8_t in[16], OwlCard& card) {
  if (memcmp(in, "OWL", 3) != 0) return false;
  card.skin = in[3] >> 4;
  card.wave = in[3] & 15;
  card.id = in[4];
  card.wear = in[5];
  int n = 0;
  for (int i = 0; i < OWL_NAME_MAX && in[6 + i]; i++)
    if (in[6 + i] >= ' ' && in[6 + i] < 127) card.name[n++] = (char)in[6 + i];
  card.name[n] = 0;
  return n > 0;
}

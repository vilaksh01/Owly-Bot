// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What is stored where, for the Storage screens: the flash inside Owly and the card in its slot.
// Each volume is split into parts like a phone's: system, apps, notes, and what is left.
#pragma once
#include <Arduino.h>

struct Part {
  const char* name;  // in English; the screen translates it
  uint64_t bytes;
};

struct Volume {
  bool present = false, binary = false;  // binary: sizes count in 1024s, as flash chips are sold
  uint64_t total = 0, used = 0;  // used is the sum of the parts; what is left is total - used
  Part parts[5];
  int count = 0;
  uint64_t freeBytes() const { return total > used ? total - used : 0; }
};

Volume volumeInside();  // the flash inside:: system, space kept for the next update, settings
Volume volumeCard();    // microSD: voice notes, apps, media, everything else. Counted once a minute at most.
String volumeSummary();     // "Internal 63%, SD 1%" for the row in Settings
String sizeLabel(uint64_t bytes, bool binary = false);  // "3.7 MB", "8.0 GB", "512 KB"
void volumesPoll();  // call from loop(): counts the card's folders a few entries at a time
void volumesWarm();  // at start-up: reads the program size now, so no screen has to wait for it later

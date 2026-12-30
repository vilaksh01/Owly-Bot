// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// How a connected computer is doing: how busy its processor is, how full its memory, and its battery. No hardware here.
// The bridge sends a reading every five seconds.
#pragma once
#include <stdint.h>

const int LOAD_KEPT = 36;                    // readings: the last three minutes
const uint32_t COMPUTER_SILENT_MS = 30000;   // after this long without one, nothing is known

struct ComputerReading {
  int cpu = 0, memory = 0;  // percent
  int battery = -1;         // percent, -1 for a computer without one
  bool charging = false;
};

struct Computer {
  uint16_t conn = 0;
  char host[33] = "";    // what it calls itself
  uint32_t heardMs = 0;  // 0: never
  uint32_t news = 0;     // counts the readings, so that a page knows when there is another
  ComputerReading now;
  uint8_t load[LOAD_KEPT] = {};  // of the processor, oldest first; the first ones are 0 until there are enough
  bool hard = false;             // it has been working hard for a while
  uint32_t hardSince = 0;
  uint8_t streak = 0;            // readings in a row that say the opposite of `hard`
};

// Keeps a reading; anything out of range is brought into it. True when the computer has just finished a long piece of hard
// work, which is worth a look: a build is done, or a film is made.
bool computerHeard(Computer& c, ComputerReading reading, uint32_t ms);
bool computerKnown(const Computer& c, uint32_t ms);  // there is a reading, and it is a recent one

// How many of `dots` are lit for a percentage: none only for nothing, and all only for everything.
int dotsLit(int percent, int dots);

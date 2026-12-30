// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/computer.h"

#include <string.h>

// A page that loads keeps a processor busy for a second or two. Work is what goes on for longer.
static const int HARD_FROM = 75, HARD_UNTIL = 50;  // percent
static const int HARD_READINGS = 3, REST_READINGS = 2;
static const uint32_t LONG_WORK_MS = 60000;

static int percent(int v) { return v < 0 ? 0 : v > 100 ? 100 : v; }

bool computerKnown(const Computer& c, uint32_t ms) { return c.heardMs && ms - c.heardMs < COMPUTER_SILENT_MS; }

bool computerHeard(Computer& c, ComputerReading reading, uint32_t ms) {
  if (c.heardMs && !computerKnown(c, ms)) {  // it slept: what it did before says nothing about now
    memset(c.load, 0, sizeof(c.load));
    c.hard = false, c.streak = 0;
  }
  c.now = reading;
  c.now.cpu = percent(reading.cpu), c.now.memory = percent(reading.memory);
  c.now.battery = reading.battery < 0 ? -1 : percent(reading.battery);
  c.now.charging = reading.charging && c.now.battery >= 0;
  memmove(c.load, c.load + 1, LOAD_KEPT - 1);
  c.load[LOAD_KEPT - 1] = (uint8_t)c.now.cpu;
  c.heardMs = ms ? ms : 1;
  c.news++;

  bool other = c.hard ? c.now.cpu < HARD_UNTIL : c.now.cpu >= HARD_FROM;
  c.streak = other ? c.streak + 1 : 0;
  if (c.streak < (c.hard ? REST_READINGS : HARD_READINGS)) return false;
  c.hard = !c.hard, c.streak = 0;
  if (c.hard) c.hardSince = ms;
  return !c.hard && ms - c.hardSince >= LONG_WORK_MS;
}

int dotsLit(int value, int dots) {
  value = percent(value);
  int lit = (value * dots + 50) / 100;
  if (value > 0 && lit == 0) return 1;
  return value < 100 && lit == dots ? dots - 1 : lit;
}

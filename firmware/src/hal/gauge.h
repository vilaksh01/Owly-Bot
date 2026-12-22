// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Turns the battery's live voltage into a percentage that does not jump about.
//
// The voltage alone is a poor guide: it sags when the screen, lights or radios draw current and
// jumps when the cable goes in or out. So the current is used to work back to the resting
// voltage, that is smoothed, and the figure shown only falls on battery and only rises on the
// cable, one percent at a time. No Arduino code here, so it can be tested on a computer.
#pragma once
#include <stdint.h>

struct Gauge {
  float rest = 0;  // smoothed resting voltage, mV
  int shown = -1;  // percent
  uint32_t steppedAt = 0;

  static constexpr float OHMS = 0.2f;  // the cell and its wiring

  // Resting voltage of a small lithium polymer cell against charge.
  static int curve(float mv) {
    static const float volts[] = {3300, 3500, 3600, 3700, 3750, 3790, 3830, 3880, 3940, 4000, 4060, 4130};
    static const float charge[] = {0, 3, 8, 18, 30, 40, 50, 60, 70, 80, 90, 100};
    if (mv <= volts[0]) return 0;
    for (int i = 1; i < 12; i++)
      if (mv < volts[i])
        return (int)(charge[i - 1] + (charge[i] - charge[i - 1]) * (mv - volts[i - 1]) / (volts[i] - volts[i - 1]) + 0.5f);
    return 100;
  }

  // mv at the terminals; ma positive into the battery, negative out of it. Call twice a second.
  // `saved` is the figure from before a restart, or -1.
  int update(float mv, float ma, bool plugged, uint32_t now, int saved = -1) {
    float sample = mv - ma * OHMS;
    rest = rest ? rest + (sample - rest) * 0.03f : sample;
    int target = curve(rest);
    bool full = plugged && ma >= 0 && ma < 30 && mv > 4120;  // the charger has finished
    if (full) target = 100;
    if (shown < 0) {
      shown = saved >= 0 && saved <= 100 && saved - target < 15 && target - saved < 15 ? saved : target;
      steppedAt = now;
      return shown;
    }
    bool wrongWay = plugged ? target <= shown : target >= shown;
    if (wrongWay) return shown;
    int gap = target > shown ? target - shown : shown - target;
    // A real cell moves a percent every minute or two: never show it moving much faster.
    uint32_t every = full ? 3000 : gap > 25 ? 5000 : plugged ? 60000 : 30000;
    if (now - steppedAt >= every) {
      steppedAt = now;
      shown += target > shown ? 1 : -1;
    }
    return shown;
  }
};

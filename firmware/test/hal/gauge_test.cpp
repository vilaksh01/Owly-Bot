// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/gauge.h"

#include "test/check.h"

TEST(chargeRisesWithTheVoltage) {
  CHECK(Gauge::curve(0) == 0 && Gauge::curve(3300) == 0 && Gauge::curve(4130) == 100 && Gauge::curve(5000) == 100);
  CHECK(Gauge::curve(3700) == 18 && Gauge::curve(3725) == 24 && Gauge::curve(3790) == 40);  // on a point and between two
  for (int mv = 3200; mv < 4200; mv++) CHECK(Gauge::curve(mv + 1) >= Gauge::curve(mv));
}

TEST(aRestartKeepsTheFigureOnlyWhenItIsNear) {
  struct {
    int saved, want;
  } cases[] = {{-1, 40}, {40, 40}, {54, 54}, {55, 40}, {26, 26}, {25, 40}, {101, 40}};  // 3790 mV is 40%
  for (auto& c : cases) {
    Gauge g;
    CHECK(g.update(3790, 0, false, 0, c.saved) == c.want);
  }
}

TEST(aLoadDoesNotLowerTheFigure) {
  Gauge g;
  CHECK(g.update(3790 - 60, -300, false, 0) == 40);  // 300 mA through 0.2 ohm hides 60 mV
}

TEST(theFigureOnlyFallsOnBatteryAndOnlyRisesOnTheCable) {
  Gauge g;
  g.update(3790, 0, false, 0);
  for (uint32_t t = 500; t < 600000; t += 500) CHECK(g.update(4000, 0, false, t) == 40);  // it recovers, and is not believed
  Gauge c;
  c.update(3790, 0, true, 0);
  for (uint32_t t = 500; t < 600000; t += 500) CHECK(c.update(3600, 0, true, t) == 40);
}

TEST(aWholeDischargeFallsOnePercentAtATime) {
  Gauge g;
  int last = g.update(4130, -100, false, 0);
  uint32_t changed = 0;
  CHECK(last == 100);
  for (uint32_t t = 500; t < 4 * 3600 * 1000u; t += 500) {  // four hours, evenly down to empty
    int now = g.update(4130 - 850.0f * t / (4 * 3600 * 1000u), -100, false, t);
    CHECK(now == last || now == last - 1);
    if (now != last) {
      CHECK(t - changed >= 5000);
      changed = t, last = now;
    }
  }
  CHECK(last <= 3);
}

TEST(aFinishedChargeReaches100) {
  Gauge g;
  g.update(4100, 20, true, 0, 96);
  int last = 0;
  for (uint32_t t = 500; t <= 20000; t += 500) last = g.update(4125, 20, true, t);
  CHECK(last == 100);
}

TEST(theClockMayStartAgain) {  // it does after 49 days
  Gauge g;
  uint32_t start = 0xFFFFFFFFu - 10000;
  g.update(3790, 0, false, start);
  int last = 40;
  for (uint32_t gone = 500; gone <= 31000; gone += 500) last = g.update(3780, 0, false, start + gone);
  CHECK(last == 39);
}

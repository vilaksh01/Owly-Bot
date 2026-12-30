// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/computer.h"

#include "test/check.h"

static ComputerReading busy(int cpu) {
  ComputerReading r;
  r.cpu = cpu, r.memory = 60;
  return r;
}

// So many readings of the same load, five seconds apart. True if one of them ended a long piece of work.
static bool goOn(Computer& c, int cpu, int readings, uint32_t& ms) {
  bool done = false;
  for (int i = 0; i < readings; i++) done |= computerHeard(c, busy(cpu), ms += 5000);
  return done;
}

TEST(aComputerIsKnownWhileItIsHeard) {
  Computer c;
  CHECK(!computerKnown(c, 5));
  computerHeard(c, busy(10), 0);  // the clock may stand at nought
  CHECK(computerKnown(c, 5));
  CHECK(computerKnown(c, COMPUTER_SILENT_MS));
  CHECK(!computerKnown(c, COMPUTER_SILENT_MS + 1));
  computerHeard(c, busy(10), 0xFFFFFFF0u);  // and pass its end
  CHECK(computerKnown(c, 100));
}

TEST(aReadingIsBroughtIntoRange) {
  Computer c;
  ComputerReading wild;
  wild.cpu = 900, wild.memory = -3, wild.battery = 400, wild.charging = true;
  computerHeard(c, wild, 1);
  CHECK(c.now.cpu == 100 && c.now.memory == 0 && c.now.battery == 100 && c.now.charging);
  wild.battery = -70;
  computerHeard(c, wild, 2);
  CHECK(c.now.battery == -1 && !c.now.charging);  // no battery, so nothing charges
  CHECK(c.news == 2);
}

TEST(theNewestLoadIsLast) {
  Computer c;
  for (int i = 1; i <= LOAD_KEPT + 4; i++) computerHeard(c, busy(i), i * 5000);
  CHECK(c.load[0] == 5 && c.load[LOAD_KEPT - 1] == LOAD_KEPT + 4);
}

TEST(aMomentOfLoadIsNotHardWork) {
  Computer c;
  uint32_t ms = 0;
  goOn(c, 100, 2, ms);
  CHECK(!c.hard);
  goOn(c, 60, 1, ms);
  goOn(c, 100, 2, ms);
  CHECK(!c.hard);
  goOn(c, 100, 1, ms);
  CHECK(c.hard);
}

TEST(hardWorkGoesOnThroughAPause) {
  Computer c;
  uint32_t ms = 0;
  goOn(c, 90, 3, ms);
  CHECK(!goOn(c, 60, 10, ms) && c.hard);  // neither hard nor at rest
  CHECK(!goOn(c, 10, 1, ms) && c.hard);
  CHECK(!goOn(c, 90, 1, ms) && c.hard);
  CHECK(goOn(c, 10, 2, ms) && !c.hard);  // more than a minute of it: worth a look
}

TEST(aShortPieceOfWorkIsNotNews) {
  Computer c;
  uint32_t ms = 0;
  goOn(c, 90, 5, ms);
  CHECK(!goOn(c, 5, 20, ms) && !c.hard);
}

TEST(aComputerThatSleptStartsAgain) {
  Computer c;
  uint32_t ms = 0;
  goOn(c, 95, 30, ms);
  CHECK(c.hard);
  ms += 3600000;
  CHECK(!goOn(c, 5, 5, ms));  // it did not finish anything just now
  CHECK(!c.hard && c.load[0] == 0 && c.load[LOAD_KEPT - 6] == 0 && c.load[LOAD_KEPT - 1] == 5);
}

TEST(dotsAreEmptyOnlyForNothingAndFullOnlyForAll) {
  CHECK(dotsLit(0, 10) == 0 && dotsLit(1, 10) == 1 && dotsLit(50, 10) == 5);
  CHECK(dotsLit(99, 10) == 9 && dotsLit(100, 10) == 10);
  CHECK(dotsLit(-5, 10) == 0 && dotsLit(500, 10) == 10);
  for (int p = 1; p <= 100; p++) CHECK(dotsLit(p, 12) >= dotsLit(p - 1, 12));
}

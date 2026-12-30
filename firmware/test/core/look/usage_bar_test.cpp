// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/usage_bar.h"

#include "test/check.h"

TEST(usageBars) {
  int w[4];
  uint64_t half[] = {50, 25, 25, 0};
  barWidths(half, 3, 100, 200, w);
  CHECK(w[0] == 100 && w[1] == 50 && w[2] == 50);
  uint64_t tiny[] = {1, 6000000000ULL, 0};  // a sliver still shows; an empty part does not
  barWidths(tiny, 3, 8000000000ULL, 280, w);
  CHECK(w[0] == 3 && w[1] > 200 && w[2] == 0);
  uint64_t full[] = {100, 1, 1};  // never wider than the bar
  barWidths(full, 3, 102, 280, w);
  CHECK(w[0] + w[1] + w[2] <= 280 && w[1] >= 3);
  uint64_t none[] = {5, 5};
  barWidths(none, 2, 0, 280, w);  // an empty volume
  CHECK(w[0] == 0 && w[1] == 0);
  barWidths(none, 2, 10, 0, w);  // no room
  CHECK(w[0] == 0 && w[1] == 0);
  uint64_t over[] = {500, 500};  // more than the total, as a card can report while it is being written
  barWidths(over, 2, 100, 100, w);
  CHECK(w[0] + w[1] <= 100);
  uint64_t crowd[] = {1, 1, 1, 1};
  barWidths(crowd, 4, 1000000, 8, w);
  CHECK(w[0] + w[1] + w[2] + w[3] <= 8);
}

TEST(theTimeOfAWindow) {
  const int32_t WEEK = 7 * 86400;
  CHECK(windowPassed(WEEK, WEEK) == 0 && windowPassed(WEEK / 2, WEEK) == 50 && windowPassed(1, WEEK) == 100);
  CHECK(windowPassed(0, WEEK) == -1 && windowPassed(-5, WEEK) == -1);         // over, or no time was given
  CHECK(windowPassed(WEEK + 1, WEEK) == -1 && windowPassed(5, 0) == -1);  // not a window of this length
}

TEST(onlyClearlyFastUseIsMarked) {
  CHECK(aheadOfTime(56, 50) && !aheadOfTime(55, 50) && !aheadOfTime(20, 50));
  CHECK(aheadOfTime(10, 0) && !aheadOfTime(9, 0));  // a first message is not a pace
  CHECK(!aheadOfTime(99, -1));
}

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/owl/pet_rules.h"

#include <string.h>

#include "test/check.h"

TEST(petRules) {
  CHECK(wearUnlocked(WEAR_CAP, 1, 0) && !wearUnlocked(WEAR_CROWN, 1, 0) && wearUnlocked(WEAR_CROWN, 1, 10));
  CHECK(wearNext(WEAR_NONE, 1, 0) == WEAR_CAP && wearNext(WEAR_CAP, 1, 0) == WEAR_NONE);
  CHECK(wearNext(WEAR_CAP, 1, 1) == WEAR_FLOWER);
  CHECK(wearLocked(1, 0) == WEAR_BOW && wearLocked(99, 99) == WEARS);
  Food f;
  CHECK(fullness(f, 0) == 100 && fullness(f, 5000000) == 100);
  f.at = 1000000, f.full = 80;
  CHECK(fullness(f, f.at) == 80 && fullness(f, f.at + 10 * HUNGER_SECONDS) == 70);
  CHECK(fullness(f, f.at + 1000 * HUNGER_SECONDS) == 0 && fullness(f, 5) == 80);
  feed(f, f.at + 100 * HUNGER_SECONDS);
  CHECK(f.full == 30);
  for (int i = 0; i < 5; i++) feed(f, f.at);
  CHECK(f.full == 100);
}

TEST(everyThingToWearHasANameAndAPrice) {
  for (int a = 0; a < WEARS; a++)
    for (int b = 0; b < a; b++) CHECK(strcmp(wearName(a), wearName(b)));
  CHECK(!strcmp(wearName(-1), wearName(0)) && !strcmp(wearName(WEARS), wearName(0)));
  CHECK(!wearUnlocked(-1, 99, 99) && !wearUnlocked(WEARS, 99, 99));
  CHECK(!wearUnlocked(WEAR_PHONES, 5, 99) && wearUnlocked(WEAR_PHONES, 6, 0));  // just below its level, and at it
  CHECK(!wearUnlocked(WEAR_PARTY, 99, 2) && wearUnlocked(WEAR_PARTY, 1, 3));
}

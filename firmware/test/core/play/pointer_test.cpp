// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/play/pointer.h"

#include "test/check.h"

TEST(pointerTests) {
  float c = 0;
  CHECK(pointerSteps(0.05f, 0.01f, 1100, c) == 0 && pointerSteps(-0.1f, 0.01f, 1100, c) == 0);  // at rest
  int total = 0;
  for (int i = 0; i < 100; i++) total += pointerSteps(0.3f, 0.01f, 1100, c);  // a gentle lean for a second
  CHECK(total > 15 && total < 80);
  c = 0;
  int quick = 0;
  for (int i = 0; i < 100; i++) quick += pointerSteps(1.0f, 0.01f, 1100, c);
  CHECK(quick >= 1090 && quick <= 1100);  // full lean: about the top speed
  c = 0;
  CHECK(pointerSteps(-1.0f, 0.01f, 1100, c) < 0 && pointerSteps(5.0f, 0.5f, 1100, c) == 127);  // sign, and the byte limit
  c = 0;
  int notches = 0;
  for (int i = 0; i < 100; i++) notches += pointerSteps(1.0f, 0.01f, 14, c);
  CHECK(notches >= 13 && notches <= 14);  // the wheel turns about 14 times a second at most
  c = 0;
  CHECK(pointerSteps(0.5f, 0, 1100, c) == 0);
}

TEST(aTapEndsAtItsLimits) {
  CHECK(padTap(8, -8, 349) && padTap(-8, 8, 0));
  CHECK(!padTap(9, 0, 100) && !padTap(-9, 0, 100) && !padTap(0, 9, 100) && !padTap(0, -9, 100) && !padTap(0, 0, 350));
}

TEST(oneReportHoldsASignedByte) {
  float carry = 0;
  CHECK(pointerSteps(1, 1, 1000, carry) == 127);
  carry = 0;
  CHECK(pointerSteps(-1, 1, 1000, carry) == -127);
  CHECK(pointerSteps(-1, 0, 1000, carry) == 0 && carry == 0);
}

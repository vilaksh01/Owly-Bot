// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/colour.h"
#include "core/data/cards.h"

#include "test/check.h"

TEST(colourTests) {
  CHECK(oklchToRgb(1, 0, 0) == 0xFFFFFF && oklchToRgb(0, 0, 0) == 0x000000);
  uint32_t grey = oklchToRgb(0.5f, 0, 0);
  CHECK((grey >> 16) == ((grey >> 8) & 255) && (grey >> 16) == (grey & 255) && (grey >> 16) > 90 && (grey >> 16) < 130);  // a mid grey
  CHECK(oklchToRgb(0.65f, 0.15f, 145) != oklchToRgb(0.65f, 0.15f, 25));
  // equal lightness reads as equal lightness: two hues at one lightness have close contrast against white
  double a = contrastRatio(oklchToRgb(0.55f, 0.12f, 250), 0xFFFFFF), b = contrastRatio(oklchToRgb(0.55f, 0.12f, 25), 0xFFFFFF);
  CHECK(a > 3.5 && a < 6 && b > 3.5 && b < 6 && (a > b ? a - b : b - a) < 1.2);
  uint32_t vivid = oklchToRgb(0.9f, 0.4f, 200);  // too much colour for a screen: still a valid colour
  CHECK(vivid <= 0xFFFFFF);
}

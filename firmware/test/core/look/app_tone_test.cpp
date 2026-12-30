// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/app_tone.h"
#include "core/data/cards.h"

#include "test/check.h"

TEST(appTones) {
  for (int hue = 0; hue < 360; hue += 3)
    for (int kind = AppTone::Vivid; kind <= AppTone::Stone; kind++) {
      AppTone t = appTone((AppTone::Kind)kind, hue);
      CHECK(contrastRatio(t.ink, t.disc) >= 3);                               // the object reads on its round
      CHECK(contrastRatio(t.shade, t.tint) >= (kind == AppTone::Sunny ? 2 : 3));
      if (kind != AppTone::Slate) CHECK(contrastRatio(t.disc, 0x000000) >= 3);  // and the round on a dark screen
    }
  CHECK(appHue("dice.lua") == appHue("dice.lua") && appHue("dice.lua") != appHue("clock.lua"));
  CHECK(appHue("") >= 0 && appHue("a long name with spaces.lua") < 360);
}

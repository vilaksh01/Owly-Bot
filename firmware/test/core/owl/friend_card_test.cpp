// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/owl/friend_card.h"

#include <string.h>

#include "test/check.h"

TEST(friendCards) {
  OwlCard a = {"Pip", 3, 7, 200, 8}, b = {};
  uint8_t air[16];
  cardWrite(a, air);
  CHECK(cardRead(air, b) && !strcmp(b.name, "Pip") && b.skin == 3 && b.wave == 7 && b.id == 200 && b.wear == 8);
  OwlCard longest = {"ABCDEFGHIJ", 0, 0, 0, 0};
  cardWrite(longest, air);
  CHECK(cardRead(air, b) && !strcmp(b.name, "ABCDEFGHIJ"));
  air[6] = 0;  // no name
  CHECK(!cardRead(air, b));
  air[6] = '\x1b', air[7] = 'x', air[8] = 0;  // control characters never reach the screen
  CHECK(cardRead(air, b) && !strcmp(b.name, "x"));
  air[0] = 'N';
  CHECK(!cardRead(air, b));
  for (uint32_t i = 0; i < 64; i++) CHECK(strlen(owlDefaultName(i)) <= OWL_NAME_MAX);
  CHECK(strcmp(owlDefaultName(1), owlDefaultName(2)) != 0);
}

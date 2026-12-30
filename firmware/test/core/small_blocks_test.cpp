// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/small_blocks.h"

#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "test/check.h"

TEST(smallBlocks) {
  std::vector<uint64_t> room(SmallBlocks::SLAB * 6 * SmallBlocks::LARGEST / SmallBlocks::STEP / 8);
  SmallBlocks pool;
  CHECK(!pool.take(8));  // nothing to hand out yet
  pool.begin(room.data(), room.size() * 8);
  void* a = pool.take(20);
  CHECK(a && pool.owns(a) && pool.room(a) == 32 && (uintptr_t)a % 8 == 0);
  CHECK(!pool.take(0) && !pool.take(SmallBlocks::LARGEST + 1) && !pool.owns(&pool));
  pool.give(a);
  CHECK(pool.take(32) == a);  // the last one given back is the next one taken
  pool.give(a);

  // Blocks never overlap, and a full pool says so and recovers.
  struct Held {
    uint8_t* p;
    size_t n;
    uint8_t mark;
  };
  std::vector<Held> held;
  int refused = 0;
  testSeed(3);
  for (int i = 0; i < 200000; i++) {
    if (testRandom() % 100 < (i / 20000 % 2 ? 40 : 60)) {
      size_t n = 1 + testRandom() % SmallBlocks::LARGEST;
      uint8_t* p = (uint8_t*)pool.take(n);
      if (!p) {
        refused++;
        continue;
      }
      memset(p, i & 255, n);
      held.push_back({p, n, (uint8_t)(i & 255)});
    } else if (!held.empty()) {
      size_t k = testRandom() % held.size();
      Held h = held[k];
      if (!std::all_of(h.p, h.p + h.n, [&](uint8_t v) { return v == h.mark; })) {
        CHECK(!"a block was written over");
        return;
      }
      pool.give(h.p);
      held[k] = held.back(), held.pop_back();
    }
  }
  CHECK(refused > 0);
}

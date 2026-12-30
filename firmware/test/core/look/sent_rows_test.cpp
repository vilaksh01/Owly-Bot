// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/sent_rows.h"

#include <stdlib.h>

#include <algorithm>
#include <vector>

#include "test/check.h"

// What the panel shows after a block is flushed through the row memory; returns the rows sent.
static int flushRows(SentRows& sent, std::vector<uint16_t>& panel, const std::vector<uint16_t>& block, int x, int y, int w) {
  int h = block.size() / w, rows = 0, first, count;
  for (int from = 0; sent.next(block.data(), x, y, w, h, from, first, count); from = first + count) {
    for (int row = first; row < first + count; row++)
      std::copy(block.begin() + row * w, block.begin() + (row + 1) * w, panel.begin() + (y + row) * 320 + x);
    rows += count;
  }
  return rows;
}
TEST(rowsSentOnce) {
  SentRows sent;
  std::vector<uint16_t> panel(320 * 240), block(320 * 24, 0x1234);
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 24);
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 0);
  block[5 * 320 + 319] ^= 1;  // the last pixel of one row
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 1);
  block[2 * 320] ^= 0x8000, block[2 * 320 + 2] ^= 0x8000;  // two that could cancel out
  block[9 * 320] ^= 0x8000;
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 2);
  std::vector<uint16_t> small(7 * 3, 0x5555);  // part of those rows drawn over: the whole ones have to go again
  CHECK(flushRows(sent, panel, small, 11, 30, 7) == 3);
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 3);
  sent.forget();
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 24);

  // Any mix of blocks leaves the panel exactly as sending everything would.
  std::vector<uint16_t> whole = panel;
  testSeed(7);
  for (int i = 0; i < 20000; i++) {
    int w = 1 + testRandom() % 320, h = 1 + testRandom() % 24, x = testRandom() % (321 - w), y = testRandom() % (241 - h);
    if (testRandom() % 2) x = 0, w = 320, y = y / 24 * 24, h = 24;
    std::vector<uint16_t> b(w * h, testRandom() % 3);
    if (testRandom() % 3 == 0) b[testRandom() % b.size()] = testRandom();
    flushRows(sent, panel, b, x, y, w);
    for (int row = 0; row < h; row++) std::copy(b.begin() + row * w, b.begin() + (row + 1) * w, whole.begin() + (y + row) * 320 + x);
    if (panel != whole) {
      CHECK(!"the panel differs");
      break;
    }
  }
}

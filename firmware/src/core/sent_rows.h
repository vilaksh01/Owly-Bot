// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Remembers what each row of the panel was last sent, as a number, so rows that come out the same are not sent
// again. Drawing is quick and the wire to the panel is slow, and most redraws change a few rows of the screen.
#pragma once
#include <stdint.h>

class SentRows {
 public:
  static const int ROWS = 240;

  // The next run of rows that has to be sent, looking from row `from` of a block `w` wide and `h` high, its corner at
  // x, y on the panel. Returns false when the rest is already there. Rows in the run are remembered as sent.
  bool next(const uint16_t* pixels, int x, int y, int w, int h, int from, int& first, int& count);

  // Something else has drawn on the panel: everything has to be sent again.
  void forget();

 private:
  struct Row {
    uint32_t print;
    int16_t x, w;  // w is 0 when the row is not known
  };
  bool changed(const uint16_t* pixels, int x, int y, int w);
  Row rows[ROWS] = {};
};

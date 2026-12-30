// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/kit/paper.h"

// Sixteen shades from ink to paper, as on a real panel.
static void shades(uint16_t (&table)[16]) {
  for (int i = 0; i < 16; i++) {
    int r = 0x17 + (0xEC - 0x17) * i / 15, g = 0x16 + (0xEA - 0x16) * i / 15, b = 0x14 + (0xE2 - 0x14) * i / 15;
    table[i] = __builtin_bswap16((uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)));
  }
}

void paperPixels(uint16_t* pixels, int x, int y, int w, int h, bool negative) {
  static uint16_t table[16];
  static bool made = false;
  if (!made) shades(table), made = true;
  for (int row = 0; row < h; row++) {
    uint16_t* p = pixels + row * w;
    uint32_t across = (y + row) * 2654435761u;  // the grain stays where it is on the panel
    for (int i = 0; i < w; i++) {
      uint32_t v = __builtin_bswap16(p[i]);
      int light = ((v >> 11) * 2 * 77 + (v >> 5 & 63) * 150 + (v & 31) * 2 * 29) >> 8;  // 0..63
      if (negative) light = 63 - light;
      uint32_t speck = (across + (x + i) * 40503u) * 2246822519u >> 29;  // 0..7
      int level = (light + 1) >> 2;
      if (level >= 15) level = speck == 0 ? 14 : 15;  // the fibre of the paper
      p[i] = table[level];
    }
  }
}

uint32_t paperColour(uint32_t rgb, bool negative) {
  int light = ((rgb >> 16 & 255) * 77 + (rgb >> 8 & 255) * 150 + (rgb & 255) * 29) >> 8;
  if (negative) light = 255 - light;
  return (uint32_t)(0x17 + (0xEC - 0x17) * light / 255) << 16 | (uint32_t)(0x16 + (0xEA - 0x16) * light / 255) << 8 |
         (uint32_t)(0x14 + (0xE2 - 0x14) * light / 255);
}

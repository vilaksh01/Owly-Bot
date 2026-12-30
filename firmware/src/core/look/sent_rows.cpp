// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/sent_rows.h"

#include <string.h>

// Every step can be undone, so two rows that differ in one place never give the same number.
static inline uint32_t mix(uint32_t h, uint32_t v) {
  h = (h ^ v) * 0x9E3779B1u;
  return h ^ (h >> 15);
}

static uint32_t fingerprint(const uint16_t* p, int n) {
  uint32_t h = 0x811C9DC5u;
  if (((uintptr_t)p & 2) && n) h = mix(h, *p++), n--;  // two pixels at a time needs an even address
  const uint16_t* words = (const uint16_t*)__builtin_assume_aligned(p, 4);
  for (int i = 0; i + 1 < n; i += 2) {
    uint32_t two;
    memcpy(&two, words + i, 4);
    h = mix(h, two);
  }
  return n & 1 ? mix(h, p[n - 1]) : h;
}

bool SentRows::changed(const uint16_t* pixels, int x, int y, int w) {
  if (y < 0 || y >= ROWS) return true;
  uint32_t print = fingerprint(pixels, w);
  Row& row = rows[y];
  if (row.w == w && row.x == x && row.print == print) return false;
  row = {print, (int16_t)x, (int16_t)w};
  return true;
}

bool SentRows::next(const uint16_t* pixels, int x, int y, int w, int h, int from, int& first, int& count) {
  while (from < h && !changed(pixels + from * w, x, y + from, w)) from++;
  if (from >= h) return false;
  first = from++;
  while (from < h && changed(pixels + from * w, x, y + from, w)) from++;
  count = from - first;
  return true;
}

void SentRows::forget() { memset(rows, 0, sizeof(rows)); }

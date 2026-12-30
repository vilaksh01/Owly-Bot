// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/look/usage_bar.h"

void barWidths(const uint64_t* parts, int count, uint64_t total, int width, int* out, int least) {
  int sum = 0, widest = 0;
  for (int i = 0; i < count; i++) {
    out[i] = 0;
    if (!parts[i] || !total || width <= 0) continue;
    uint64_t share = parts[i] > total ? total : parts[i];
    int w = (int)(share * (uint64_t)width / total);
    out[i] = w < least ? least : w;
    sum += out[i];
    if (out[i] > out[widest]) widest = i;
  }
  while (sum > width && out[widest] > least) out[widest]--, sum--;  // the minimums came out of the biggest
  for (int i = 0; sum > width && i < count; i++)
    while (sum > width && out[i] > 1) out[i]--, sum--;  // too many parts for even the minimum: thinner
}

int windowPassed(int32_t left, int32_t whole) {
  if (left <= 0 || whole <= 0 || left > whole) return -1;
  return (int)(100 - (int64_t)left * 100 / whole);
}

bool aheadOfTime(int used, int passed) { return passed >= 0 && used >= 10 && used > passed + 5; }

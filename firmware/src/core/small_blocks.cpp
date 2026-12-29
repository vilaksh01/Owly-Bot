// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/small_blocks.h"

void SmallBlocks::begin(void* memory, size_t bytes) {
  base = (uint8_t*)memory;
  slabs = memory ? bytes / SLAB : 0;
  if (slabs > MOST_SLABS) slabs = MOST_SLABS;
}

void* SmallBlocks::take(size_t n) {
  if (!n || n > LARGEST) return nullptr;
  size_t k = (n - 1) / STEP, size = (k + 1) * STEP;
  if (Free* f = free[k]) {
    free[k] = f->next;
    return f;
  }
  if ((size_t)(end[k] - fresh[k]) < size) {
    if (used == slabs) return nullptr;
    kind[used] = k;
    fresh[k] = base + used++ * SLAB;
    end[k] = fresh[k] + SLAB;
  }
  void* p = fresh[k];
  fresh[k] += size;
  return p;
}

void SmallBlocks::give(void* p) {
  size_t k = kind[((uint8_t*)p - base) / SLAB];
  Free* f = (Free*)p;
  f->next = free[k];
  free[k] = f;
}

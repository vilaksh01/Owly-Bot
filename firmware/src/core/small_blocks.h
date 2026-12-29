// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Small pieces of memory, handed out and taken back in a few steps. A screen is made of hundreds of them, and the
// system's allocator takes longer over each one than drawing it does. Not safe to share between tasks by itself.
#pragma once
#include <stddef.h>
#include <stdint.h>

class SmallBlocks {
 public:
  static const size_t STEP = 16, LARGEST = 256, SLAB = 4096;

  void begin(void* memory, size_t bytes);  // aligned to 8, and kept for good
  void* take(size_t n);                    // null when n is 0 or too large, or when there is no room left
  void give(void* p);                      // only for a block it owns
  bool owns(const void* p) const { return (uintptr_t)p - (uintptr_t)base < slabs * SLAB; }
  size_t room(const void* p) const { return (kind[((uintptr_t)p - (uintptr_t)base) / SLAB] + 1) * STEP; }

 private:
  static const size_t MOST_SLABS = 128;
  struct Free {
    Free* next;
  };
  uint8_t* base = nullptr;
  size_t slabs = 0, used = 0;
  uint8_t kind[MOST_SLABS] = {};  // the size of the blocks in each slab
  Free* free[LARGEST / STEP] = {};
  uint8_t *fresh[LARGEST / STEP] = {}, *end[LARGEST / STEP] = {};  // the part of the newest slab not used yet
};

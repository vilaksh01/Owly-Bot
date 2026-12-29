// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// One number for everything a page was built from. News that leaves the number as it was needs no new page. Every step can
// be undone, so two made of the same parts that differ in one of them are never equal.
#pragma once
#include <stddef.h>
#include <stdint.h>

struct BuiltFrom {
  uint32_t value = 0x811C9DC5u;

  BuiltFrom& number(uint32_t v) {
    value = (value ^ v) * 0x9E3779B1u;
    value ^= value >> 15;
    return *this;
  }
  BuiltFrom& text(const char* s) {  // its end counts too: "ab", "c" is not "a", "bc"
    do number((uint8_t)*s);
    while (*s++);
    return *this;
  }
  BuiltFrom& bytes(const void* data, size_t size) {
    for (const uint8_t *p = (const uint8_t*)data, *end = p + size; p < end; p++) number(*p);
    return *this;
  }
  bool operator==(const BuiltFrom& other) const { return value == other.value; }
};

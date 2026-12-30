// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/command.h"

#include <string.h>

const Command* commandFind(const Command* table, size_t count, const char* line, const char*& words) {
  const Command* best = nullptr;
  size_t longest = 0;
  for (const Command* c = table; c < table + count; c++) {
    size_t length = strlen(c->name);
    if (length <= longest || strncmp(line, c->name, length) != 0) continue;
    const char* rest = line + length;
    if (*rest && *rest != ' ') continue;  // "pages" is not "page"
    if (*rest) rest++;
    if (*rest ? c->takes == Takes::Nothing : c->takes == Takes::Words) continue;
    best = c, longest = length, words = rest;
  }
  return best;
}

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Finds a typed command in a table. The longest name wins, so "call on" is found before "call NAME" wherever each stands.
#pragma once
#include <stddef.h>
#include <stdint.h>

enum class Takes : uint8_t { Nothing, Maybe, Words };  // what may follow the name

struct Command {
  const char* name;
  Takes takes;
  void (*run)(const char* words);  // what follows the name, "" when nothing does
  const char* help;
};

// Null when the line is none of them. `words` then points at what follows the name.
const Command* commandFind(const Command* table, size_t count, const char* line, const char*& words);

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/command.h"

#include <string.h>

#include "test/check.h"

TEST(typedCommands) {
  const Command table[] = {{"call", Takes::Maybe, nullptr, ""}, {"call on", Takes::Nothing, nullptr, ""},
                           {"page", Takes::Words, nullptr, ""}, {"mem", Takes::Nothing, nullptr, ""}};
  const char* words = nullptr;
  auto find = [&](const char* line) {
    const Command* c = commandFind(table, 4, line, words);
    return c ? (int)(c - table) : -1;
  };
  CHECK(find("call") == 0 && !strcmp(words, ""));
  CHECK(find("call Ada Lovelace") == 0 && !strcmp(words, "Ada Lovelace"));
  CHECK(find("call on") == 1 && !strcmp(words, ""));  // it once rang as somebody called "on"
  CHECK(find("call once") == 0 && !strcmp(words, "once"));
  CHECK(find("call on hold") == 0 && !strcmp(words, "on hold"));
  CHECK(find("page 4") == 2 && !strcmp(words, "4"));
  CHECK(find("page") == -1 && find("page ") == -1 && find("pages 4") == -1);
  CHECK(find("mem") == 3 && find("mem x") == -1 && find("memo") == -1);
  CHECK(find("") == -1 && find("{\"cmd\":\"call\"}") == -1);
}

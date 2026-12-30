// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/script_text.h"

#include <string.h>

#include <string>

#include <initializer_list>

#include "test/check.h"

TEST(scriptText) {
  Lines lines = splitLines("a\r\n  b\n\nc");
  CHECK(lines.size() == 4 && lines[0] == "a" && lines[1] == "  b" && lines[2].empty() && lines[3] == "c");
  CHECK(joinLines(lines) == "a\n  b\n\nc\n");
  CHECK(splitLines("").empty());
  CHECK(splitLines("a\n").size() == 1);
  CHECK(indentAfter("for i = 1, 5 do") == "  ");
  CHECK(indentAfter("  if x then  -- why") == "    ");
  CHECK(indentAfter("local function go(a)") == "  ");
  CHECK(indentAfter("local t = {") == "  ");
  CHECK(indentAfter("  owly.wait(5)") == "  ");
  CHECK(indentAfter("local todo = sudo").empty());  // words that only end like "do"
  CHECK(indentAfter("x = 1 -- then").empty());
  CHECK(scriptFileName("My test") == "My_test.lua");
  CHECK(scriptFileName("  ../../etc ") == "etc.lua");
  CHECK(scriptFileName("go.lua") == "go.lua");
  CHECK(scriptFileName("!!!").empty());
  CHECK(scriptFileName(std::string(60, 'a')).size() == 28);
  CHECK(scriptTitle("My_test.lua") == "My test");
  std::string what;
  CHECK(errorLine("go.lua:12: unexpected symbol", "go.lua", what) == 12 && what == "unexpected symbol");
  CHECK(errorLine("Done\ngo.lua:3: boom\nmore", "go.lua", what) == 3 && what == "boom");
  CHECK(errorLine("Stopped", "go.lua", what) == 0);
  CHECK(bundledMarker("-- owly:bundled 3 (x)") && !bundledMarker("-- mine"));
}

TEST(aBlockIsKnownByItsLastWord) {
  CHECK(indentAfter("repeat") == "  " && indentAfter("else") == "  " && indentAfter("do") == "  " && indentAfter("f(") == "  ");
  CHECK(indentAfter("\tdo") == "    ");  // a tab is two spaces
  CHECK(indentAfter("my_do").empty() && indentAfter("f(x)").empty() && indentAfter("").empty() && indentAfter("do  ") == "  ");
}

TEST(onlyThisScriptsLineIsReported) {
  std::string what;
  for (const char* said : {"", "other.lua:3: boom", "go.lua:: boom", "go.lua:x: boom", "go.lua:0: boom", "go.lua:7 boom"})
    CHECK(errorLine(said, "go.lua", what) == 0);
  CHECK(errorLine("go.lua:3: boom", "", what) == 0 && errorLine("go.lua:3:boom", "go.lua", what) == 3 && what == "boom");
  CHECK(scriptFileName("a--b__c  d") == "a--b_c_d.lua");
}

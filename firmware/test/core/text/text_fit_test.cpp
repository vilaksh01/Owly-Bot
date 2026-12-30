// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/text_fit.h"

#include <string>

#include "test/check.h"

TEST(textFitTests) {
  // every character is 6 pixels wide here, so a column of 60 holds ten
  TextWidth six = [](const std::string& t) { return (int)t.size() * 6; };
  Fitted f = fitLines("+44 20 7946 0000", 120, 1, six);
  CHECK(f.lines.size() == 1 && f.lines[0] == "+44 20 7946 0000" && !f.cut);  // fits as it is
  f = fitLines("+44 20 7946 0000", 60, 2, six);
  CHECK(f.lines.size() == 2 && f.lines[0] == "+44 20" && f.lines[1] == "7946 0000" && !f.cut);  // breaks at a space, not in a number
  f = fitLines("+44 20 7946 0000", 90, 2, six);  // evenly, not "+44 20 7946" and "0000"
  CHECK(f.lines.size() == 2 && f.lines[0] == "+44 20" && f.lines[1] == "7946 0000" && !f.cut);
  f = fitLines("ada.lovelace@analytical-engines.org", 150, 2, six);
  CHECK(f.lines.size() == 2 && f.lines[0] == "ada.lovelace@" && f.lines[1] == "analytical-engines.org" && !f.cut);
  f = fitLines("ada.lovelace@analytical-engines.org", 60, 2, six);
  CHECK(f.cut && f.lines.size() == 2 && f.lines[1].size() >= 4 && f.lines[1].substr(f.lines[1].size() - 3) == "...");
  f = fitLines("example.org/ada/projects/owly", 108, 2, six);
  CHECK(f.lines.size() == 2 && f.lines[0] == "example.org/ada/" && f.lines[1] == "projects/owly" && !f.cut);
  f = fitLines("a@very-long-domain-name.example.com", 150, 2, six);  // not "a@" alone on a line
  CHECK(f.lines.size() == 2 && f.lines[0].size() > 8);
  f = fitLines("Supercalifragilistic", 60, 2, six);  // one long word: cut where it must be
  CHECK(f.lines.size() == 2 && f.lines[0].size() == 10);
  f = fitLines("", 60, 2, six);
  CHECK(f.lines.empty() && !f.cut);
  f = fitLines("   Ada Lovelace  ", 200, 1, six);
  CHECK(f.lines.size() == 1 && f.lines[0] == "Ada Lovelace");
  // never inside a letter: three-byte letters, six pixels each
  TextWidth wide = [](const std::string& t) {
    int n = 0;
    for (unsigned char c : t) n += (c & 0xC0) == 0x80 ? 0 : 6;
    return n;
  };
  f = fitLines("\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE5\x90\x8D\xE5\x89\x8D", 24, 2, wide);  // 6 letters, 4 per line
  CHECK(f.lines.size() == 2 && f.lines[0].size() == 12 && f.lines[1].size() == 6 && !f.cut);
  std::string cutText = "\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E\xE3\x81\xAE\xE5\x90\x8D\xE5\x89\x8D\xE5\x89\x8D\xE5\x89\x8D\xE5\x89\x8D";
  f = fitLines(cutText, 24, 1, wide);
  CHECK(f.cut && f.lines.size() == 1);
  for (const std::string& line : f.lines)
    for (size_t k = 0; k < line.size(); k++)
      if (((unsigned char)line[k] & 0xC0) == 0x80) CHECK(k > 0 && ((unsigned char)line[k - 1] >= 0x80));  // continuation bytes follow a lead
}

TEST(linesAreFilledOrEven) {
  TextWidth six = [](const std::string& t) { return (int)t.size() * 6; };
  Fitted f = fitLines("one two three four five six", 60, 3, six);  // the first is filled, the last two are even
  CHECK(f.lines.size() == 3 && f.lines[0] == "one two" && f.lines[1] == "three four" && f.lines[2] == "five six" && !f.cut);
  f = fitLines("aaaa bbbb cccc dddd eeee", 60, 2, six);  // too much for two
  CHECK(f.lines.size() == 2 && f.lines[0] == "aaaa bbbb" && f.lines[1] == "cccc dd..." && f.cut);
  f = fitLines("aa,bb cc", 42, 2, six);  // two places as even as each other: the space
  CHECK(f.lines.size() == 2 && f.lines[0] == "aa,bb" && f.lines[1] == "cc");
  CHECK(fitLines("word", 60, 0, six).lines.empty());
}

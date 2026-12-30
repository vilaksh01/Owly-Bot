// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/note_text.h"

#include <string.h>

#include <string>

#include <initializer_list>

#include "test/check.h"

TEST(noteText) {
  CHECK(noteFileName("Buy milk\nand eggs") == "Buy milk.md");
  CHECK(noteFileName("## Plan: a/b [draft]?") == "Plan ab draft.md");
  CHECK(noteFileName("   ") == "Note.md");
  CHECK(noteFileName("...hidden") == "hidden.md");
  CHECK(noteFileName(std::string(39, 'a') + "\xc3\xa9") == std::string(39, 'a') + ".md");  // no half characters
  CHECK(noteNameSafe("Buy milk.md"));
  CHECK(!noteNameSafe("../x.md") && !noteNameSafe("a\\b.md") && !noteNameSafe(".hidden.md") && !noteNameSafe("a.wav"));
  CHECK(textHash("") == 2166136261u && textHash("a") == 0xe40c292cu);
  CHECK(parseClock("18:30") == 18 * 60 + 30);
  CHECK(parseClock("1830") == 18 * 60 + 30);
  CHECK(parseClock("6pm") == 18 * 60);
  CHECK(parseClock("12 am") == 0);
  CHECK(parseClock("630") == 6 * 60 + 30);
  CHECK(parseClock("7") == 7 * 60);
  CHECK(parseClock("7.45 PM") == 19 * 60 + 45);
  CHECK(parseClock("25:00") < 0 && parseClock("12:60") < 0 && parseClock("13pm") < 0 && parseClock("soon") < 0);
  CHECK(parseClock("") < 0 && parseClock("1:234") < 0);
}

TEST(aNoteNameEndsWell) {
  CHECK(noteFileName("a.b") == "a.b.md" && noteFileName("Milk. .") == "Milk.md" && noteFileName("Tab\there") == "Tabhere.md");
  for (const char* letter : {"\xc3\xa9", "\xe6\x9c\x88", "\xf0\x9f\xa6\x89"})  // two, three and four bytes
    for (int before = 34; before < 42; before++) {
      std::string name = noteFileName(std::string(before, 'a') + letter);
      bool whole = name == std::string(before, 'a') + letter + ".md";
      CHECK(whole || name.find_first_not_of('a') == name.size() - 3);  // all of the letter, or none of it
    }
}

TEST(aNoteNameIsSafeAtItsLimits) {
  CHECK(!noteNameSafe(".md") && noteNameSafe("a.md"));
  CHECK(noteNameSafe(std::string(61, 'a') + ".md") && !noteNameSafe(std::string(62, 'a') + ".md"));
  CHECK(!noteNameSafe("a/b.md") && !noteNameSafe("a\nb.md"));
}

TEST(aTimeAtItsLimits) {
  CHECK(parseClock("23:59") == 23 * 60 + 59 && parseClock("0:00") == 0 && parseClock("24:00") < 0);
  CHECK(parseClock("1am") == 60 && parseClock("12pm") == 12 * 60 && parseClock("0am") < 0 && parseClock("12345") < 0);
}

TEST(aLetterCutInHalfIsLeftOut) {
  for (const char* half : {"\xc3", "\xe0\xa4", "\xe6\x9c", "\xf0\x9f\xa6"}) CHECK(noteFileName(std::string("ab") + half) == "ab.md");
  CHECK(noteFileName("\xe0\xa4\x95") == "\xe0\xa4\x95.md");
}

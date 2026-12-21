// SPDX-License-Identifier: Apache-2.0
// Tests for the parts with no hardware in them. Run: sh test/run.sh
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "core/friend_card.h"
#include "core/pet_rules.h"
#include "core/calc.h"
#include "core/note_text.h"
#include "core/owl_mind.h"
#include "core/script_text.h"
#include "hal/gauge.h"

static int failures = 0;
#define CHECK(x) \
  do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failures++; } } while (0)

static bool near(const char* expression, double want) {
  double got = 0;
  return calcEval(expression, true, 7, got) && fabs(got - want) < 1e-9;
}

static void calculator() {
  CHECK(near("2+3*4", 14));
  CHECK(near("2pi", 6.283185307179586));
  CHECK(near("3(4+1", 15));  // a missing bracket is assumed
  CHECK(near("sin(90)", 1));
  CHECK(near("5!", 120));
  CHECK(near("ans+1", 8));
  double r = 0;
  CHECK(!calcEval("", true, 0, r));
  CHECK(!calcEval("2+*", true, 0, r));
  char text[24];
  calcFormat(0.1 + 0.2, text, sizeof(text));
  CHECK(!strcmp(text, "0.3"));
  // Long or deeply nested input must fail cleanly, never overflow.
  char deep[2000];
  memset(deep, '(', sizeof(deep) - 1);
  deep[sizeof(deep) - 1] = 0;
  calcEval(deep, true, 0, r);
  char tiny[4];
  calcFormat(123456789.0, tiny, sizeof(tiny));
  CHECK(strlen(tiny) < sizeof(tiny));
}

static void scriptText() {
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

static void noteText() {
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

static void rhythm() {
  Rhythm r;
  CHECK(!rhythmUsual(r, 9) && !rhythmQuiet(r, 3));  // it claims nothing before it knows you
  for (uint32_t day = 100; day < 106; day++) {
    CHECK(rhythmUse(r, day, 9));
    CHECK(!rhythmUse(r, day, 9));  // once an hour: nothing new to save
  }
  CHECK(rhythmUsual(r, 9));
  CHECK(rhythmQuiet(r, 3));
  CHECK(!rhythmUse(r, 106, 24));
  rhythmUse(r, 140, 20);  // five weeks away: the old habit has faded
  CHECK(!rhythmUsual(r, 9));
}

static void owlMoods() {
  Motion m;
  CHECK(motionFeed(m, 0, 0, 1, 0) == Moved::No);
  CHECK(motionFeed(m, 0, 0, 1, 3000) == Moved::No);
  CHECK(motionFeed(m, 0.4f, 0, 0.9f, 3100) == Moved::Lifted);  // moved after lying still
  CHECK(motionFeed(m, -0.4f, 0, 0.9f, 3200) == Moved::No);     // and is now in the hand
  CHECK(motionFeed(m, 2.0f, 1.0f, 1.0f, 3300) == Moved::Shaken);

  Mind mind;
  CHECK(owlMoved(mind, Moved::Shaken, OWL_AWAKE, false, 100000) == OWL_DIZZY);
  CHECK(owlMoved(mind, Moved::Shaken, OWL_DIZZY, false, 100500) == OWL_DIZZY);  // the same shake
  CHECK(owlMoved(mind, Moved::Shaken, OWL_AWAKE, false, 105000) == OWL_ANGRY);  // again!
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 200000) == OWL_PLAYFUL);
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 260000) == OWL_GRUMPY);
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 2000000) == OWL_PLAYFUL);  // forgiven
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, true, 4000000) == OWL_GRUMPY);    // at night
  CHECK(owlMoved(mind, Moved::Lifted, OWL_AWAKE, false, 4100000) == OWL_CURIOUS);

  Around a = {};
  a.faceDown = true;
  CHECK(owlNext(mind, a) == OWL_ASLEEP);
  a.hot = true;
  CHECK(owlNext(mind, a) == OWL_HOT);
  a = Around();
  for (int i = 0; i < 40; i++) {  // unprovoked, it is never cross or sad
    Mood next = owlNext(mind, a);
    CHECK(next != OWL_ANGRY && next != OWL_SAD && next != OWL_GRUMPY && next < OWL_MOODS);
  }
}

static void friendCards() {
  OwlCard a = {"Pip", 3, 7, 200, 8}, b = {};
  uint8_t air[16];
  cardWrite(a, air);
  CHECK(cardRead(air, b) && !strcmp(b.name, "Pip") && b.skin == 3 && b.wave == 7 && b.id == 200 && b.wear == 8);
  OwlCard longest = {"ABCDEFGHIJ", 0, 0, 0, 0};
  cardWrite(longest, air);
  CHECK(cardRead(air, b) && !strcmp(b.name, "ABCDEFGHIJ"));
  air[6] = 0;  // no name
  CHECK(!cardRead(air, b));
  air[6] = '\x1b', air[7] = 'x', air[8] = 0;  // control characters never reach the screen
  CHECK(cardRead(air, b) && !strcmp(b.name, "x"));
  air[0] = 'N';
  CHECK(!cardRead(air, b));
  for (uint32_t i = 0; i < 64; i++) CHECK(strlen(owlDefaultName(i)) <= OWL_NAME_MAX);
  CHECK(strcmp(owlDefaultName(1), owlDefaultName(2)) != 0);
}

static void petRules() {
  CHECK(wearUnlocked(WEAR_CAP, 1, 0) && !wearUnlocked(WEAR_CROWN, 1, 0) && wearUnlocked(WEAR_CROWN, 1, 10));
  CHECK(wearNext(WEAR_NONE, 1, 0) == WEAR_CAP && wearNext(WEAR_CAP, 1, 0) == WEAR_NONE);
  CHECK(wearNext(WEAR_CAP, 1, 1) == WEAR_FLOWER);
  CHECK(wearLocked(1, 0) == WEAR_BOW && wearLocked(99, 99) == WEARS);
  Food f;
  CHECK(fullness(f, 0) == 100 && fullness(f, 5000000) == 100);
  f.at = 1000000, f.full = 80;
  CHECK(fullness(f, f.at) == 80 && fullness(f, f.at + 10 * HUNGER_SECONDS) == 70);
  CHECK(fullness(f, f.at + 1000 * HUNGER_SECONDS) == 0 && fullness(f, 5) == 80);
  feed(f, f.at + 100 * HUNGER_SECONDS);
  CHECK(f.full == 30);
  for (int i = 0; i < 5; i++) feed(f, f.at);
  CHECK(f.full == 100);
}

int main() {
  petRules();
  friendCards();
  scriptText();
  noteText();
  rhythm();
  owlMoods();
  calculator();
  printf("%s\n", failures ? "tests failed" : "all tests passed");
  return failures != 0;
}

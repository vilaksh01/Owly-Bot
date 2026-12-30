// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Tests for the parts with no hardware in them. Run: sh test/run.sh
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <vector>

#include "core/update/update_seal.h"
#include "core/look/bubbles.h"
#include "core/command.h"
#include "core/look/app_tone.h"
#include "core/look/edge_light.h"
#include "core/look/lamp_light.h"
#include "core/look/sent_rows.h"
#include "core/small_blocks.h"
#include "core/play/controller.h"
#include "core/owl/friend_card.h"
#include "core/owl/pet_rules.h"
#include "core/calc.h"
#include "core/text/note_text.h"
#include "core/owl/owl_mind.h"
#include "core/data/folders.h"
#include "core/lang.h"
#include "core/look/usage_bar.h"
#include "core/music/beat.h"
#include "core/look/png.h"
#include "core/data/weather.h"
#include "core/text/phone_messages.h"
#include "core/play/pointer.h"
#include "core/data/cards.h"
#include "core/music/music_log.h"
#include "core/look/colour.h"
#include "core/text/text_fit.h"
#include "core/text/script_text.h"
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
  CHECK(owlMoved(mind, Moved::Lifted, OWL_GROOVE, false, 300000) == OWL_PLAYFUL);  // lifted while listening to music
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 2000000) == OWL_PLAYFUL);  // forgiven
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, true, 4000000) == OWL_GRUMPY);    // at night
  CHECK(owlMoved(mind, Moved::Lifted, OWL_AWAKE, false, 4100000) == OWL_CURIOUS);

  Motion pose;
  auto kept = [&](float x, float y, float z) { pose.x = x, pose.y = y, pose.z = z; return postureOf(pose); };
  CHECK(kept(0, 0, 1) == Posture::Flat);
  CHECK(kept(0, 0, -1) == Posture::FaceDown);
  CHECK(kept(0, 1, 0) == Posture::Upright);
  CHECK(kept(0, 0.85f, 0.5f) == Posture::Upright);        // propped on a stand
  CHECK(kept(0, -1, 0) == Posture::UpsideDown);           // hanging on a branch
  CHECK(kept(-1, 0, 0) == Posture::OnSide && kept(1, 0.1f, 0) == Posture::OnSide);
  CHECK(kept(0.3f, 0.4f, 0.6f) == Posture::Held);
  CHECK(owlPlaced(Posture::Upright, Posture::UpsideDown) == OWL_DIZZY);
  CHECK(owlPlaced(Posture::Upright, Posture::Flat) == OWL_YAWN);
  CHECK(owlPlaced(Posture::Held, Posture::Upright) == OWL_AWAKE);  // carried about: no remark
  CHECK(owlPlaced(Posture::Flat, Posture::Flat) == OWL_AWAKE);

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

// A translation that breaks the screen is worse than none: no duplicates, nothing empty, only letters the
// fonts have, not much longer than the English, and a heading stays a heading.
static void translations() {
  CHECK(trCount() > 100);
  CHECK(!strcmp(tr("Settings", LANG_EN), "Settings") && !strcmp(tr("Settings", LANG_DE), "Einstellungen"));
  CHECK(!strcmp(tr("A sentence nobody translated", LANG_FR), "A sentence nobody translated"));
  CHECK(!strcmp(tr("Settings", 99), "Settings") && !strcmp(tr("Settings", -1), "Settings"));
  for (int i = 0; i < trCount(); i++) {
    const char* en = trEnglish(i);
    for (int j = i + 1; j < trCount(); j++) CHECK(strcmp(en, trEnglish(j)));
    bool heading = true;
    for (const char* c = en; *c; c++) heading &= !(*c >= 'a' && *c <= 'z');
    for (int l = 1; l < LANGS; l++) {
      const char* s = trRow(i, l);
      size_t len = 0;
      bool latin = true, upper = true;
      for (const unsigned char* c = (const unsigned char*)s; *c; c++) {
        if (*c >= 0x80 && *c != 0xC2 && *c != 0xC3 && (c == (const unsigned char*)s || (c[-1] != 0xC2 && c[-1] != 0xC3))) latin = false;
        if (*c < 0xC0) len++;  // letters, not bytes
        upper &= !(*c >= 'a' && *c <= 'z');
      }
      bool asian = l >= LANG_ZH;  // its letters come from the generated fonts, and it has no capitals
      if (asian) latin = true, upper = true;
      if (!(len && latin && len <= strlen(en) * 2 + 8 && (!heading || upper))) printf("  bad translation: %s -> %s (%d)\n", en, s, l);
      CHECK(len && latin && len <= strlen(en) * 2 + 8);
      CHECK(!heading || upper);
    }
  }
}

static void awayDays() {
  Rhythm r;
  CHECK(rhythmAway(r, 20000) == 0);  // the first time ever: nothing to miss
  rhythmUse(r, 20000, 9);
  CHECK(rhythmAway(r, 20000) == 0 && rhythmAway(r, 20001) == 1 && rhythmAway(r, 20005) == 5);
  CHECK(rhythmAway(r, 19990) == 0);  // a clock that went backwards
}

static void moodsOfTheBody() {
  Mind mind;
  Around a = {};
  a.music = true;
  CHECK(owlNext(mind, a) == OWL_GROOVE);  // it listens to the music
  a.lively = true;
  bool danced = false, listened = false;
  for (int i = 0; i < 6; i++) {  // loud music: it dances now and then, and listens in between
    Mood m = owlNext(mind, a);
    danced |= m == OWL_PLAYFUL, listened |= m == OWL_GROOVE;
  }
  CHECK(danced && listened);
  a.lively = false;
  a.lateNight = true;
  CHECK(owlNext(mind, a) != OWL_GROOVE);  // not at night, when it is meant to be asleep
  CHECK(owlAsleepAt(23, 2, 2) && owlAsleepAt(0, 2, 2) && owlAsleepAt(5, 2, 2));  // the default: 11 PM for 7 hours
  CHECK(!owlAsleepAt(22, 2, 2) && !owlAsleepAt(6, 2, 2) && !owlAsleepAt(12, 2, 2));
  CHECK(owlAsleepAt(21, 0, 5) && owlAsleepAt(6, 0, 5) && !owlAsleepAt(7, 0, 5));  // 9 PM for 10 hours
  CHECK(!owlAsleepAt(0, 4, 0) && owlAsleepAt(1, 4, 0) && owlAsleepAt(5, 4, 0) && !owlAsleepAt(6, 4, 0));  // 1 AM for 5
  CHECK(owlAsleepAt(23, 99, 99) && !owlAsleepAt(-1, 2, 2) && !owlAsleepAt(24, 2, 2));  // a bad saved value is the default
  a = Around();
  a.music = a.waiting = true;
  Mood m = owlNext(mind, a);
  CHECK(m == OWL_CURIOUS || m == OWL_SURPRISED);  // an agent that needs you comes first
  for (int i = 0; i < OWL_MOODS; i++) CHECK(owlMoodMs((Mood)i) >= 600);  // every mood has a length of its own
  CHECK(!owlHot(false, 45) && !owlHot(false, 62) && owlHot(false, 63));  // warm from charging is not hot
  CHECK(owlHot(true, 59) && !owlHot(true, 57));                          // once hot, it stays hot until it has cooled
  CHECK(!owlHot(false, -1) && !owlHot(true, -1) && !owlHot(true, 130));  // no reading, or nonsense, is not believed
  CHECK(owlMoodMs(OWL_FULL) > 0 && owlMoodMs(OWL_LOW) > 0 && owlMoodMs(OWL_CHARGING) > 0);
}

static void dates() {
  char t[64];
  dateText(t, sizeof t, DATE_LONG, 2, 22, 11, LANG_EN);
  CHECK(!strcmp(t, "Tuesday, 22 December"));
  dateText(t, sizeof t, DATE_LONG, 2, 22, 11, LANG_ES);
  CHECK(!strcmp(t, "martes, 22 de diciembre"));
  dateText(t, sizeof t, DATE_LONG, 2, 22, 11, LANG_JA);
  CHECK(!strcmp(t, "12月22日 火曜日"));
  dateText(t, sizeof t, DATE_LONG, 2, 22, 11, LANG_KO);
  CHECK(!strcmp(t, "12월 22일 화요일"));
  dateText(t, sizeof t, DATE_SHORT, 2, 5, 0, LANG_DE);
  CHECK(!strcmp(t, "5. Jan"));
  dateText(t, sizeof t, DATE_WEEKDAY_SHORT, 0, 1, 2, LANG_ZH);
  CHECK(!strcmp(t, "周日 3月1日"));
  CHECK(!strcmp(monthShort(11, LANG_FR), "déc.") && !strcmp(monthShort(0, LANG_KO), "1월"));
  CHECK(dateText(t, 8, DATE_LONG, 6, 31, 11, LANG_PT) > 0);  // cut short, never over the end
  CHECK(dateText(t, sizeof t, DATE_LONG, 99, 1, 99, 99) > 0);  // nonsense in, something sane out
  for (int l = 0; l < LANGS; l++)
    for (int d = 0; d < 7; d++) {
      CHECK(dateText(t, sizeof t, DATE_WEEKDAY, d, 1, 0, l) > 0);
      CHECK(dateText(t, sizeof t, DATE_LONG, d, 28, d, l) > 0);
    }
}

static void usageBars() {
  int w[4];
  uint64_t half[] = {50, 25, 25, 0};
  barWidths(half, 3, 100, 200, w);
  CHECK(w[0] == 100 && w[1] == 50 && w[2] == 50);
  uint64_t tiny[] = {1, 6000000000ULL, 0};  // a sliver still shows; an empty part does not
  barWidths(tiny, 3, 8000000000ULL, 280, w);
  CHECK(w[0] == 3 && w[1] > 200 && w[2] == 0);
  uint64_t full[] = {100, 1, 1};  // never wider than the bar
  barWidths(full, 3, 102, 280, w);
  CHECK(w[0] + w[1] + w[2] <= 280 && w[1] >= 3);
  uint64_t none[] = {5, 5};
  barWidths(none, 2, 0, 280, w);  // an empty volume
  CHECK(w[0] == 0 && w[1] == 0);
  barWidths(none, 2, 10, 0, w);  // no room
  CHECK(w[0] == 0 && w[1] == 0);
  uint64_t over[] = {500, 500};  // more than the total, as a card can report while it is being written
  barWidths(over, 2, 100, 100, w);
  CHECK(w[0] + w[1] <= 100);
  uint64_t crowd[] = {1, 1, 1, 1};
  barWidths(crowd, 4, 1000000, 8, w);
  CHECK(w[0] + w[1] + w[2] + w[3] <= 8);
}

// Sixteen kHz of a kick drum every `bpm`, a hi-hat between, and some noise: loudness of the kick is `amp`.
static int drumBeats(float bpm, float seconds, float amp, float noise, float* tempo, bool hats = true) {
  BeatFinder f;
  int beats = 0, n = (int)(seconds * 16000), every = (int)(16000 * 60 / bpm);
  unsigned seed = 12345;
  int16_t chunk[512];
  for (int i = 0; i < n; i += 512) {
    for (int k = 0; k < 512; k++) {
      int at = (i + k) % every, t = i + k;
      float since = at / 16000.0f, v = 0;
      v += amp * sinf(6.2832f * 60 * since) * expf(-since * 25);  // thump: 60 Hz, gone in 100 ms
      if (hats && at > every / 2 && at < every / 2 + 160) v += amp * 0.2f * ((seed = seed * 1103515245u + 12345u) >> 16 & 255) / 128.0f - amp * 0.2f;
      v += noise * (((seed = seed * 1103515245u + 12345u) >> 16 & 1023) / 512.0f - 1);
      chunk[k] = (int16_t)(t < 0 ? 0 : v);
    }
    beats += f.feed(chunk, 512);
  }
  if (tempo) *tempo = f.bpm();
  return beats;
}

// Four seconds of one sound, then what the finder says it is made of.
static void soundMakeup(bool low, float amp, float* bass, float* treble, float* loud) {
  BeatFinder f;
  unsigned seed = 7;
  int16_t chunk[512];
  for (int i = 0; i < 4 * 16000; i += 512) {
    for (int k = 0; k < 512; k++) {
      float v = low ? amp * sinf(6.2832f * 70 * (i + k) / 16000.0f) : amp * (((seed = seed * 1103515245u + 12345u) >> 16 & 1023) / 512.0f - 1);
      chunk[k] = (int16_t)v;
    }
    f.feed(chunk, 512);
  }
  *bass = f.bass(), *treble = f.treble(), *loud = f.loud();
}

static void beatFinder() {
  float bass, treble, loud;
  soundMakeup(true, 8000, &bass, &treble, &loud);  // a deep note is bass
  CHECK(bass > 0.6f && treble < 0.3f && loud > 0.6f);
  soundMakeup(false, 8000, &bass, &treble, &loud);  // hiss is treble
  CHECK(treble > 0.6f && bass < 0.3f);
  soundMakeup(true, 20, &bass, &treble, &loud);  // room noise is neither
  CHECK(bass == 0 && treble == 0 && loud == 0);
  float bpm = 0;
  int beats = drumBeats(120, 20, 9000, 300, &bpm);  // 40 kicks in twenty seconds
  CHECK(beats >= 36 && beats <= 44);
  CHECK(bpm > 115 && bpm < 125);
  beats = drumBeats(96, 20, 4000, 200, &bpm);  // slower, and quieter
  CHECK(beats >= 28 && beats <= 36);
  CHECK(bpm > 92 && bpm < 100);
  CHECK(drumBeats(120, 20, 9000, 300, &bpm, false) >= 36);  // with no hi-hat, the same
  CHECK(drumBeats(120, 20, 0, 300, &bpm) <= 2);  // only room noise
  CHECK(drumBeats(120, 20, 0, 0, &bpm) == 0 && bpm == 0);  // silence
  CHECK(drumBeats(120, 20, 40, 10, &bpm) == 0);  // a kick too faint to be music
  BeatFinder tone;  // a steady note has no beat, and a note held a long time keeps none
  int16_t chunk[512];
  int found = 0;
  for (int i = 0; i < 40; i++) {
    for (int k = 0; k < 512; k++) chunk[k] = (int16_t)(6000 * sinf(6.2832f * 440 * (i * 512 + k) / 16000.0f));
    found += tone.feed(chunk, 512);
  }
  CHECK(found <= 1 && tone.bpm() == 0 && !tone.quiet() && tone.level() > 20);
  tone.reset();
  CHECK(tone.quiet() && tone.level() == 0);
  int16_t odd[7] = {1, -1, 5, -5, 9, -9, 3};  // a few samples, an uneven number, nothing at all
  tone.feed(odd, 7);
  tone.feed(odd, 0);
  CHECK(!tone.feed(nullptr, 0));
}

static void pngPiece(const uint8_t* p, size_t n, void* user) { ((std::vector<uint8_t>*)user)->insert(((std::vector<uint8_t>*)user)->end(), p, p + n); }

static uint32_t pngCrc(const uint8_t* p, size_t n) {
  uint32_t c = 0xFFFFFFFF;
  for (size_t i = 0; i < n; i++) {
    c ^= p[i];
    for (int k = 0; k < 8; k++) c = c & 1 ? (c >> 1) ^ 0xEDB88320 : c >> 1;
  }
  return ~c;
}

static uint32_t pngBe(const uint8_t* p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

// Inflate for the fixed codes (and stored blocks), the only kinds the writer makes.
static bool pngInflate(const uint8_t* z, size_t n, std::vector<uint8_t>& out) {
  size_t at = 0;
  int bit = 0;
  auto get = [&](int count) {  // least significant bit first
    uint32_t v = 0;
    for (int i = 0; i < count; i++) {
      if (at >= n) return (uint32_t)0xFFFFFFFF;
      v |= (uint32_t)(z[at] >> bit & 1) << i;
      if (++bit == 8) bit = 0, at++;
    }
    return v;
  };
  static const int base[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int extra[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
  static const int dextra[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  for (bool last = false; !last;) {
    last = get(1) == 1;
    uint32_t kind = get(2);
    if (kind == 0) {
      if (bit) at++, bit = 0;
      if (at + 4 > n) return false;
      size_t len = z[at] | z[at + 1] << 8;
      if ((len ^ 0xFFFF) != (size_t)(z[at + 2] | z[at + 3] << 8) || at + 4 + len > n) return false;
      out.insert(out.end(), z + at + 4, z + at + 4 + len);
      at += 4 + len;
      continue;
    }
    if (kind != 1) return false;
    for (;;) {
      uint32_t v = 0;
      for (int i = 0; i < 7; i++) v = v << 1 | get(1);
      int symbol;
      if (v <= 23) symbol = 256 + v;
      else {
        v = v << 1 | get(1);
        if (v >= 48 && v <= 191) symbol = v - 48;
        else if (v >= 192 && v <= 199) symbol = 280 + v - 192;
        else v = v << 1 | get(1), symbol = 144 + v - 400;
      }
      if (symbol < 256) {
        out.push_back((uint8_t)symbol);
      } else if (symbol == 256) {
        break;
      } else {
        if (symbol > 285) return false;
        int i = symbol - 257, length = base[i] + (int)get(extra[i]);
        uint32_t d = 0;
        for (int k = 0; k < 5; k++) d = d << 1 | get(1);
        if (d > 29) return false;
        size_t distance = dbase[d] + get(dextra[d]);
        if (distance > out.size()) return false;
        for (int k = 0; k < length; k++) out.push_back(out[out.size() - distance]);
      }
      if (at > n) return false;
    }
  }
  if (bit) at++;
  return at + 4 == n;  // what is left is the Adler sum
}

// Reads a PNG back the way a viewer would: chunks and their checksums, the deflate stream, the Adler
// sum and the "up" filter.
static bool pngRead(const std::vector<uint8_t>& f, int w, int h, std::vector<uint8_t>& rgb, size_t* packed = nullptr) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  if (f.size() < 8 || memcmp(f.data(), sig, 8)) return false;
  std::vector<uint8_t> z;
  bool header = false, end = false;
  for (size_t at = 8; at + 12 <= f.size();) {
    uint32_t n = pngBe(&f[at]);
    if (at + 12 + n > f.size() || pngCrc(&f[at + 4], 4 + n) != pngBe(&f[at + 8 + n])) return false;
    if (!memcmp(&f[at + 4], "IHDR", 4)) header = n == 13 && (int)pngBe(&f[at + 8]) == w && (int)pngBe(&f[at + 12]) == h && f[at + 16] == 8 && f[at + 17] == 2;
    if (!memcmp(&f[at + 4], "IDAT", 4)) z.insert(z.end(), f.begin() + at + 8, f.begin() + at + 8 + n);
    if (!memcmp(&f[at + 4], "IEND", 4)) end = at + 12 == f.size();
    at += 12 + n;
  }
  if (!header || !end || z.size() < 6 || z[0] != 0x78) return false;
  if (packed) *packed = z.size();
  std::vector<uint8_t> raw;
  if (!pngInflate(z.data() + 2, z.size() - 2, raw)) return false;
  uint32_t a = 1, b = 0;
  for (uint8_t v : raw) a = (a + v) % 65521, b = (b + a) % 65521;
  if (pngBe(&z[z.size() - 4]) != (b << 16 | a) || raw.size() != (size_t)h * (1 + w * 3)) return false;
  rgb.assign((size_t)w * h * 3, 0);
  for (int y = 0; y < h; y++) {
    uint8_t filter = raw[y * (1 + w * 3)];
    if (filter > 2 || (y == 0 && filter == 2)) return false;
    for (int i = 0; i < w * 3; i++)
      rgb[y * w * 3 + i] = raw[y * (1 + w * 3) + 1 + i] + (filter == 2 ? rgb[(y - 1) * w * 3 + i] : 0);
  }
  return true;
}

static void weatherWords() {
  CHECK(weatherSky(0) == Sky::Clear && weatherSky(2) == Sky::Partly && weatherSky(3) == Sky::Cloudy);
  CHECK(weatherSky(45) == Sky::Fog && weatherSky(53) == Sky::Drizzle && weatherSky(63) == Sky::Rain && weatherSky(81) == Sky::Rain);
  CHECK(weatherSky(73) == Sky::Snow && weatherSky(86) == Sky::Snow && weatherSky(96) == Sky::Storm && weatherSky(250) == Sky::Cloudy);
  CHECK(std::string(skyWords(Sky::Storm)) == "Storm" && std::string(skyWords(Sky::Partly)) == "Partly cloudy");
  CHECK(tempText(214, false) == "21\xC2\xB0" && tempText(-4, false) == "0\xC2\xB0" && tempText(-16, false) == "-2\xC2\xB0");
  CHECK(tempText(214, true) == "71\xC2\xB0" && tempText(0, true) == "32\xC2\xB0" && tempText(-400, true) == "-40\xC2\xB0");
  CHECK(placeValid(18.52f, 73.86f) && placeValid(-33.9f, 151.2f) && !placeValid(0, 0) && !placeValid(91, 10) && !placeValid(10, 181));
  CHECK(mapLink(18.5204f, 73.8567f) == "https://www.openstreetmap.org/?mlat=18.5204&mlon=73.8567#map=14/18.5204/73.8567");
  CHECK(weatherAge(10) == "Now" && weatherAge(300) == "5 min ago" && weatherAge(7200) == "2 h ago" && weatherAge(90000) == "Old");
}

static void screenshotPng() {
  const int sizes[][2] = {{1, 1}, {3, 2}, {320, 240}, {17, 500}, {4000, 3}};  // from a pixel to the widest row
  for (auto& s : sizes) {
    int w = s[0], h = s[1];
    std::vector<uint16_t> px(w * h);
    for (int i = 0; i < w * h; i++) px[i] = (uint16_t)(i * 2654435761u >> 7);
    std::vector<uint8_t> file, rgb;
    CHECK(pngWrite(px.data(), w, h, pngPiece, &file));
    CHECK(pngRead(file, w, h, rgb));
    bool same = rgb.size() == (size_t)w * h * 3;
    for (int i = 0; same && i < w * h; i++) {  // the same 5 and 6 bit colours, widened to 8
      uint16_t v = px[i];
      same = rgb[i * 3] == ((v >> 11) * 255 + 15) / 31 && rgb[i * 3 + 1] == (((v >> 5) & 63) * 255 + 31) / 63 &&
             rgb[i * 3 + 2] == ((v & 31) * 255 + 15) / 31;
    }
    CHECK(same);
  }
  {  // a screen of flat colour with a bar and some text-like specks packs small, and reads back the same
    std::vector<uint16_t> px(320 * 240, 0x0841);
    for (int y = 40; y < 80; y++)
      for (int x = 20; x < 300; x++) px[y * 320 + x] = 0x04BF;
    for (int i = 0; i < 400; i++) px[(100 + i / 20) * 320 + 30 + i * 7 % 250] = 0xFFFF;
    std::vector<uint8_t> file, rgb;
    size_t packed = 0;
    CHECK(pngWrite(px.data(), 320, 240, pngPiece, &file) && pngRead(file, 320, 240, rgb, &packed));
    CHECK(file.size() < 8000);
    bool same = true;
    for (int i = 0; same && i < 320 * 240; i++) same = rgb[i * 3] == ((px[i] >> 11) * 255 + 15) / 31;
    CHECK(same);
  }
  {  // the checker that watches the card's copy: whole, in odd pieces, flipped, cut short, with a tail
    std::vector<uint16_t> px(64 * 48);
    for (size_t i = 0; i < px.size(); i++) px[i] = (uint16_t)(i * 2654435761u >> 9);
    std::vector<uint8_t> file;
    pngWrite(px.data(), 64, 48, pngPiece, &file);
    auto feedBy = [](const std::vector<uint8_t>& f, size_t step) {
      PngCheck c;
      for (size_t i = 0; i < f.size(); i += step) c.feed(&f[i], f.size() - i < step ? f.size() - i : step);
      return c.ok();
    };
    CHECK(feedBy(file, file.size()) && feedBy(file, 1) && feedBy(file, 7) && feedBy(file, 512));
    std::vector<uint8_t> flipped = file;
    flipped[file.size() / 2] ^= 0x10;
    CHECK(!feedBy(flipped, 512) && !feedBy(flipped, 1));
    CHECK(!feedBy(std::vector<uint8_t>(file.begin(), file.end() - 1), 512));  // cut short
    std::vector<uint8_t> longer = file;
    longer.push_back(0);
    CHECK(!feedBy(longer, 512));  // something after IEND
    CHECK(!feedBy(std::vector<uint8_t>(), 1) && !feedBy(std::vector<uint8_t>(file.begin(), file.begin() + 8), 8));
  }
  std::vector<uint8_t> none;
  uint16_t one = 0;
  CHECK(!pngWrite(nullptr, 4, 4, pngPiece, &none) && !pngWrite(&one, 0, 4, pngPiece, &none) &&
        !pngWrite(&one, 4, 0, pngPiece, &none) && !pngWrite(&one, 5000, 5, pngPiece, &none) && none.empty());
  uint16_t white[4] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF}, black[4] = {};
  std::vector<uint8_t> f, rgb;
  pngWrite(white, 2, 2, pngPiece, &f);
  CHECK(pngRead(f, 2, 2, rgb) && rgb[0] == 255 && rgb[11] == 255);  // white stays white
  f.clear();
  pngWrite(black, 2, 2, pngPiece, &f);
  CHECK(pngRead(f, 2, 2, rgb) && rgb[0] == 0 && rgb[11] == 0);
  f[f.size() - 20] ^= 1;  // a flipped bit is noticed
  CHECK(!pngRead(f, 2, 2, rgb));
}

static void folderLayout() {
  Folders f;
  foldersShipped(f);
  CHECK(f.count() == 2 && f.name(0) == "Tools" && f.name(1) == "More");
  CHECK(f.where("L9") == 0 && f.where("L2") == 1 && f.where("L0") == -1);  // Calc in Tools, Inbox on the shelf
  CHECK(f.where("Cbounce.lua") == -1);                                      // a new app starts on the shelf

  int games = f.make("Games");  // Bounce, Dice and Paint, dropped onto each other
  CHECK(games == 2 && f.name(games) == "Games");
  f.put("Cbounce.lua", games), f.put("Cdice.lua", games), f.put("Cpaint.lua", games);
  CHECK(f.count(games) == 3 && f.where("Cdice.lua") == games);

  f.rename(games, "  Fun and games, and more  ");  // spaces trimmed, cut to ten letters
  CHECK(f.name(games) == "Fun and ga");
  f.rename(games, "   ");  // an empty name changes nothing
  CHECK(f.name(games) == "Fun and ga");

  Folders again;
  again.load(f.save());  // survives a restart
  CHECK(again.count() == 3 && again.where("Cpaint.lua") == games && again.name(games) == "Fun and ga");
  CHECK(again.where("L9") == 0);

  f.put("Cbounce.lua", -1), f.put("Cdice.lua", -1);  // taking out
  CHECK(f.where("Cbounce.lua") == -1 && f.count(games) == 1);
  f.put("Cpaint.lua", -1);  // the last one out: the folder is gone
  CHECK(!f.exists(games) && f.count() == 2);
  CHECK(f.make("Again") == games);  // its place is free for the next

  Folders full;  // never more folders than there is room for
  for (int i = 0; i < Folders::MAX; i++) CHECK(full.make("x") == i);
  CHECK(full.make("y") == -1);

  Folders rough;  // damaged or hand-edited text is read as far as it makes sense
  rough.load("F\t0\tOne\nM\t0\tL1\nM\t5\tL2\nnonsense\nF\tx\tBad\nM\t0\t\nF\t1\n\t\t\n");
  CHECK(rough.count() == 1 && rough.where("L1") == 0 && rough.where("L2") == -1);
  rough.put("L3\tx\n", 0);  // control characters are not kept in a key
  CHECK(rough.save().find('\r') == std::string::npos && rough.where("L3x") == 0);
  f.rename(games, "\xF0\x9F\x8E\xAE games and fun");  // an emoji counts as one letter
  CHECK(f.name(games) == "\xF0\x9F\x8E\xAE games an");
  rough.put("L4", 6);  // a folder that does not exist
  CHECK(rough.where("L4") == -1);
}

static void textFitTests() {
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

static void colourTests() {
  CHECK(oklchToRgb(1, 0, 0) == 0xFFFFFF && oklchToRgb(0, 0, 0) == 0x000000);
  uint32_t grey = oklchToRgb(0.5f, 0, 0);
  CHECK((grey >> 16) == ((grey >> 8) & 255) && (grey >> 16) == (grey & 255) && (grey >> 16) > 90 && (grey >> 16) < 130);  // a mid grey
  CHECK(oklchToRgb(0.65f, 0.15f, 145) != oklchToRgb(0.65f, 0.15f, 25));
  // equal lightness reads as equal lightness: two hues at one lightness have close contrast against white
  double a = contrastRatio(oklchToRgb(0.55f, 0.12f, 250), 0xFFFFFF), b = contrastRatio(oklchToRgb(0.55f, 0.12f, 25), 0xFFFFFF);
  CHECK(a > 3.5 && a < 6 && b > 3.5 && b < 6 && (a > b ? a - b : b - a) < 1.2);
  uint32_t vivid = oklchToRgb(0.9f, 0.4f, 200);  // too much colour for a screen: still a valid colour
  CHECK(vivid <= 0xFFFFFF);
}

static void bubbleCloud() {
  using namespace bubbles;
  Cloud c;
  c.begin(30, 320, 192);
  CHECK(c.middle() == 0 && fabsf(c.at(0).x - 160) < 0.01f && fabsf(c.at(0).y - 96) < 0.01f);
  CHECK(c.hit(160, 96) == 0 && c.hit(2, 2) == -1);
  auto apart = [&] {  // none runs into another, wherever the cloud is
    for (int i = 0; i < c.count(); i++)
      for (int j = 0; j < i; j++) {
        Spot a = c.at(i), b = c.at(j);
        if (a.x < -20 || a.x > 340 || a.y < -20 || a.y > 212) continue;
        CHECK(hypotf(a.x - b.x, a.y - b.y) > (a.size + b.size) / 2 - 2.5f);  // a couple of pixels, among the smallest
      }
  };
  apart();
  for (int i = 0; i < 40; i++) c.drag(-9, 4), apart();
  CHECK(c.middle() > 0);

  c.letGo(-2.5f, 1);  // thrown far past the end, it comes back to rest with an app in the middle
  int steps = 0;
  while (c.step(16) && steps < 400) steps++;
  Spot m = c.at(c.middle());
  CHECK(steps > 5 && steps < 150 && fabsf(m.x - 160) < 0.5f && fabsf(m.y - 96) < 0.5f);
  CHECK(!c.step(16));

  c.toggle();  // all of them
  while (c.step(16)) {}
  CHECK(c.zoom() < 0.95f);
  for (int i = 0; i < c.count(); i++) {
    Spot s = c.at(i);
    CHECK(s.x > 0 && s.x < 320 && s.y > 0 && s.y < 192 && c.hit(s.x, s.y) == i);
  }
  apart();
  c.toggle();
  while (c.step(16)) {}
  CHECK(fabsf(c.zoom() - 1) < 0.001f);

  c.begin(30, 320, 192);
  c.hold();
  Spot was = c.at(0);
  c.pinch(1.3f, was.x, was.y);  // what is between the fingers stays there
  CHECK(fabsf(c.at(0).x - was.x) < 0.01f && c.at(0).size > was.size * 1.29f);
  for (int i = 0; i < 20; i++) c.pinch(1.5f, 100, 50);
  CHECK(c.zoom() < 1.7f);
  for (int i = 0; i < 40; i++) c.pinch(0.5f, 100, 50);
  CHECK(c.zoom() > 0.4f);

  c.begin(0, 320, 192);  // no apps
  CHECK(c.middle() == -1 && c.hit(160, 96) == -1 && !c.step(16));
  c.begin(500, 320, 192);
  CHECK(c.count() == MOST);
}

// Something to show is never darker than nothing to show: with the saver on, music used to put the lights out and silence
// brought them back.
static void lightsInSaver() {
  for (int glow = 0; glow < 3; glow++)
    for (int saving = 0; saving < 3; saving++)
      for (bool screen : {false, true})
        CHECK(!lamp::shows(true, glow, saving, screen) || lamp::shows(false, glow, saving, screen));
  CHECK(lamp::shows(false, 1, 1, true) && lamp::shows(false, 1, 1, false));       // On holds against the gentle saver
  CHECK(!lamp::shows(false, 0, 1, true) && !lamp::shows(true, 0, 1, true));       // Auto does not
  for (int glow = 0; glow < 3; glow++) CHECK(!lamp::shows(false, glow, 2, true));  // and nothing does against the strong one
  CHECK(lamp::shows(false, 2, 0, true) && !lamp::shows(true, 2, 0, true));        // Off is only about the calm light
}

static void sideLights() {
  using namespace lamp;
  for (int y = 0; y < 5; y++) {  // the bars are the two sides of the ring, and mirror each other
    CHECK(fabsf(place(0, y) + place(1, y) - 1) < 1e-5f);
    CHECK(place(0, y) > 0.62f && place(0, y) < 0.88f && (!y || place(0, y) > place(0, y - 1)));
  }
  Lamp off = of(0xFF0000, 0), full = of(0xFFFFFF, 1), dim = of(0x800000, 1);
  CHECK(off.r == 0 && full.r > 0.999f && full.g > 0.999f && dim.r > 0.999f && dim.g == 0);  // the hue at full, not a dark red

  for (float v = 0; v <= 255; v += 0.25f) {  // four frames together are the quarter step that one cannot show
    int sum = 0;
    for (unsigned i = 0; i < 4; i++) sum += step(v, i);
    CHECK(fabsf(sum / 4.0f - v) < 0.13f);
  }
  Lamp l;
  for (int i = 0; i < 100; i++) {
    Lamp before = l;
    l = towards(l, full, 8, 60, 180);
    CHECK(l.r >= before.r && l.r - before.r < 0.14f);
  }
  CHECK(l.r > 0.99f);

  for (uint32_t c : {0xFFFFFFu, 0xFF0000u, 0xFFB46Bu, 0x00FFFFu}) {  // a torch stays within what the supply gives
    Lamp a = torch(c, 1), b = torch(c, 0.5f);
    CHECK(a.r + a.g + a.b <= 1.651f && a.r + a.g + a.b > 0.99f && b.r + b.g + b.b < a.r + a.g + a.b);
  }

  for (int m = 0; m < OWL_MOODS; m++) {  // every mood glows
    Feeling feel = feelingOf((Mood)m);
    CHECK(feel.pace > 0.3f && feel.pace < 4 && feel.light > 0.3f && feel.light <= 1.25f);
  }
  CHECK(feelingOf(OWL_ASLEEP).pace < feelingOf(OWL_AWAKE).pace && feelingOf(OWL_AWAKE).pace < feelingOf(OWL_PLAYFUL).pace);

  // A slow breath moves through many steps, even on Low, and never jumps.
  edge::Hues hues = edge::huesOf(0xF0342B);
  float least = 255, most = 0, last = -1;
  for (float t = 2; t < 13; t += 0.008f) {
    edge::Light a = edge::lightAt(edge::Look::Calm, t, place(0, 2), hues, {});
    Lamp shown = of(a.colour, a.strength);
    float v = 255 * 0.27f * std::max(shown.r, std::max(shown.g, shown.b));
    if (last >= 0) CHECK(fabsf(v - last) < 1);
    last = v, least = std::min(least, v), most = std::max(most, v);
  }
  CHECK(least > 3 && most > 5 * least);

  float chroma = 1;  // themes give their own colours, and a grey one no colour at all
  CHECK(fabsf(hueOf(oklchToRgb(0.6f, 0.15f, 200)) - 200) < 3);
  hueOf(0x808080, &chroma);
  CHECK(chroma < 0.01f);
  CHECK(edge::huesOf(0x1E8BFF).stop[1] != hues.stop[1]);
}

static void appTones() {
  for (int hue = 0; hue < 360; hue += 3)
    for (int kind = AppTone::Vivid; kind <= AppTone::Stone; kind++) {
      AppTone t = appTone((AppTone::Kind)kind, hue);
      CHECK(contrastRatio(t.ink, t.disc) >= 3);                               // the object reads on its round
      CHECK(contrastRatio(t.shade, t.tint) >= (kind == AppTone::Sunny ? 2 : 3));
      if (kind != AppTone::Slate) CHECK(contrastRatio(t.disc, 0x000000) >= 3);  // and the round on a dark screen
    }
  CHECK(appHue("dice.lua") == appHue("dice.lua") && appHue("dice.lua") != appHue("clock.lua"));
  CHECK(appHue("") >= 0 && appHue("a long name with spaces.lua") < 360);
}

static void musicTests() {
  MusicLog log;
  TrackStat top[5];
  ArtistStat artists[5];
  CHECK(log.top(top, 5) == 0 && log.totalSeconds() == 0 && log.artists(artists, 5) == 0);
  log.heard("", "Nobody", 10), log.heard(nullptr, "x", 10), log.heard("Song", "Band", 0);  // nothing to count
  CHECK(log.count() == 0);
  for (int i = 0; i < 29; i++) log.heard("Song A", "Band", 1);
  CHECK(log.top(top, 5) == 1 && top[0].plays == 0 && top[0].seconds == 29);  // not yet a play: under 30 s
  log.heard("  song a ", "BAND", 1);                                             // the same song, in any case
  CHECK(log.count() == 1 && log.top(top, 5) == 1 && top[0].plays == 1 && top[0].seconds == 30);
  log.heard("Song A", "Band", 60);  // still the same listening: not another play
  CHECK(log.top(top, 5) == 1 && top[0].plays == 1 && top[0].seconds == 90);
  log.heard("Song B", "Band", 40);
  log.heard("Song A", "Band", 40);  // back to A: that is a new start, so another play
  CHECK(log.top(top, 5) == 2 && std::string(top[0].title) == "Song A" && top[0].plays == 2 && top[0].seconds == 130);
  CHECK(std::string(top[1].title) == "Song B" && top[1].plays == 1);
  log.heard("Solo", "Other", 200);
  CHECK(log.top(top, 2) == 2 && std::string(top[0].title) == "Solo" && std::string(top[1].title) == "Song A");
  CHECK(log.artists(artists, 5) == 2 && std::string(artists[0].name) == "Other" && artists[0].seconds == 200 && std::string(artists[1].name) == "Band" && artists[1].seconds == 130 + 40 && artists[1].plays == 3);
  CHECK(log.totalSeconds() == 130 + 40 + 200);
  log.heard("No artist", "", 5);
  CHECK(log.artists(artists, 5) == 2);  // a song with no artist is not anybody's
  // the table is full: the song listened to least makes room
  MusicLog many;
  char name[16];
  for (int i = 0; i < MUSIC_KEPT + 5; i++) {
    snprintf(name, sizeof(name), "Song %d", i);
    many.heard(name, "X", 10 + i);
  }
  CHECK(many.count() == MUSIC_KEPT);
  CHECK(many.top(top, 1) == 1 && std::string(top[0].title) == "Song 34");
  // putting it back
  MusicLog again;
  again.restore(log.table(), log.count());
  CHECK(again.count() == log.count() && !again.changed() && again.totalSeconds() == log.totalSeconds());
  again.clear();
  CHECK(again.count() == 0 && again.top(top, 5) == 0);
  // a long title is cut on a letter, never in half
  MusicLog cut;
  std::string long_(60, 'a');
  cut.heard(long_.c_str(), "A", 1);
  CHECK(cut.top(top, 1) == 1 && strlen(top[0].title) == sizeof(top[0].title) - 1);
  std::string wide = std::string(38, 'a') + "\xE6\x97\xA5\xE6\x9C\xAC";  // 38 bytes then two 3-byte letters
  cut.heard(wide.c_str(), "A", 1);
  CHECK(cut.count() == 2);
  for (const TrackStat* t = cut.table(); t < cut.table() + cut.count(); t++) CHECK(strlen(t->title) <= 39);
}

static void cardTests() {
  Card c;
  CardLive none;
  CHECK(cardPayload(c, none).empty());  // a contact needs a name
  strcpy(c.name, "Ada Lovelace"), strcpy(c.org, "Analytical; Engines, Ltd"), strcpy(c.role, "Programmer");
  strcpy(c.phone, "+44 20 7946 0000"), strcpy(c.email, "ada@example.org"), strcpy(c.url, "example.org/ada");
  std::string v = cardPayload(c, none);
  CHECK(v.find("BEGIN:VCARD\nVERSION:3.0\nN:Lovelace;Ada;;;\nFN:Ada Lovelace\n") == 0);
  CHECK(v.find("ORG:Analytical\\; Engines\\, Ltd\n") != std::string::npos);  // ; and , are escaped
  CHECK(v.find("URL:https://example.org/ada\n") != std::string::npos && v.find("EMAIL:ada@example.org\n") != std::string::npos);
  CHECK(v.size() >= 9 && v.compare(v.size() - 9, 9, "END:VCARD") == 0);
  CHECK(cardFits(v));
  strcpy(c.name, "Yamada Taro"), c.order = 1;  // family name first, as in Japan, China and Korea
  CHECK(cardPayload(c, none).find("N:Yamada;Taro;;;\nFN:Yamada Taro\n") != std::string::npos);
  strcpy(c.name, "Kim"), c.order = 1;
  CHECK(cardPayload(c, none).find("N:Kim;;;;\n") != std::string::npos);
  c.order = 0;
  strcpy(c.name, "Madonna");  // one name: family only
  CHECK(cardPayload(c, none).find("N:Madonna;;;;\n") != std::string::npos);
  strcpy(c.note, "Met at the fair");
  CHECK(cardPayload(c, none).find("NOTE:Met at the fair\n") != std::string::npos);
  memset(c.note, 'x', 119);  // enough to overflow a code
  CHECK(!cardFits(cardPayload(c, none)));

  Card link;
  link.kind = CardKind::Link;
  CHECK(cardPayload(link, none).empty());
  strcpy(link.url, "  owly.dev/docs ");
  CHECK(cardPayload(link, none) == "https://owly.dev/docs");
  strcpy(link.url, "http://a.b");
  CHECK(cardPayload(link, none) == "http://a.b" && webAddress("tel:+1") == "tel:+1" && webAddress("").empty());

  Card mail;
  mail.kind = CardKind::Email;
  strcpy(mail.email, "nobody");
  CHECK(cardPayload(mail, none).empty());
  strcpy(mail.email, "me@example.org");
  CHECK(cardPayload(mail, none) == "mailto:me@example.org");

  Card note;
  note.kind = CardKind::Text;
  CHECK(cardPayload(note, none).empty());
  strcpy(note.note, " Hello\nthere ");
  CHECK(cardPayload(note, none) == "Hello\nthere");

  Card tok;
  tok.kind = CardKind::Tokens;
  CardLive live;
  CHECK(cardPayload(tok, live) == std::string(HOME_PAGE));  // unknown use is not claimed
  live.tokens = 1234567;
  strcpy(tok.name, "Sam");
  CHECK(cardPayload(tok, live) == std::string("Sam: 1.2M tokens in 5 h with Owly\n") + HOME_PAGE);
  strcpy(tok.url, "sam.dev");
  CHECK(cardPayload(tok, live).find("\nhttps://sam.dev") != std::string::npos);
  CHECK(tokenText(-1).empty() && tokenText(0) == "0" && tokenText(999) == "999" && tokenText(1000) == "1k" && tokenText(540999) == "540k");
  CHECK(tokenText(1000000) == "1.0M" && tokenText(9999999) == "9.9M" && tokenText(12000000) == "12M");

  Card music;
  music.kind = CardKind::Music;
  CHECK(cardPayload(music, none).empty());  // no history: nothing is claimed
  CardLive heard;
  heard.tracks[0] = "Song A - Band", heard.tracks[1] = "Song B - Band", heard.trackCount = 2;
  CHECK(cardPayload(music, heard) == std::string("My top tracks\n1. Song A - Band\n2. Song B - Band\n") + HOME_PAGE);
  std::string longTitle(60, 'x');
  for (int i = 0; i < 5; i++) heard.tracks[i] = longTitle.c_str();
  heard.trackCount = 5;
  CHECK(cardFits(cardPayload(music, heard)));  // as many as the code can hold, never more
  Card owl;
  owl.kind = CardKind::Owl;
  CHECK(cardPayload(owl, none).empty());
  CardLive pet;
  pet.pet = "Hoot", pet.level = 3;
  CHECK(cardPayload(owl, pet) == std::string("Hoot, an Owly owl, level 3\n") + HOME_PAGE);

  // the code is drawn as big as the room allows, in whole pixels
  CHECK(qrModules(10) == 21 && qrModules(14) == 21 && qrModules(15) == 25 && qrModules(213) == 57 && qrModules(214) == 61 && qrModules(9999) == 0);
  CHECK(qrScale(213, 192) == 3 && qrScale(100, 192) == 4 && qrScale(10, 192) == 5 && qrScale(100, 192, 3) == 3 && qrScale(412, 100) == 1 && qrScale(9999, 192) == 0);
  CHECK(57 * qrScale(213, 192) <= 192 && 21 * qrScale(10, 192) <= 192);

  // every palette can be read: words on paper, the accent beside them, and the code on its plate
  for (int look = 0; look < LOOKS; look++) {
    const CardPalette& p = cardPalette(look);
    CHECK(contrastRatio(p.text, p.bg) >= 7.0);
    CHECK(contrastRatio(p.dim, p.bg) >= 4.5);
    CHECK(contrastRatio(p.accent, p.bg) >= 4.5);  // as large text and as a small mark
    CHECK(contrastRatio(qrInk(look), qrPlate(look)) >= 7.0);
    CHECK(qrInk(look) == p.qrInk && qrPlate(look) == p.qrPlate && cardLookName(look) == std::string(p.name));
  }
  CHECK(std::string(cardPalette(99).name) == "Neutral" && std::string(cardDecoName(2)) == "Stripe" && std::string(cardDecoName(9)) == "Plain");
  CHECK(std::string(cardToneName(0)) == "Light" && std::string(cardToneName(3)) == "Dark" && std::string(cardLookName(5)) == "Orange");
  CHECK(std::string(cardLayoutName(2)) == "Text right" && std::string(cardSizeName(1)) == "Large" && cardDesigns(CardKind::Contact) == 5 && cardDesigns(CardKind::Owl) == 3 && cardDesigns(CardKind::Music) == 3);
  CHECK(cardTemplates() >= 38);
  int perGroup[GROUPS] = {};
  for (int i = 0; i < cardTemplates(); i++) perGroup[cardTemplate(i).group]++;
  for (int g = 0; g < GROUPS; g++) CHECK(perGroup[g] >= 4);  // every heading has something under it
  CHECK(std::string(cardGroupName(1)) == "Events" && std::string(cardGroupName(99)) == "Work");
  for (int i = 0; i < cardTemplates(); i++) {
    const CardTemplate& t = cardTemplate(i);
    CHECK((int)t.kind < (int)CardKind::COUNT && t.layout < LAYOUTS && t.design < cardDesigns(t.kind) && t.look < LOOKS && t.deco < DECOS && t.size < SIZES && t.order < 2);
    Card c = cardFromTemplate(i);
    CHECK(c.kind == t.kind && c.look == t.look && c.deco == t.deco && !c.title[0]);  // the list names it by its kind until you give it a title
  }
  CHECK(cardFromTemplate(-5).kind == cardTemplate(0).kind);
  int all = 0, owls = 0, midnight = 0, misses = 0;
  for (int i = 0; i < cardTemplates(); i++) {
    all += cardTemplateMatches(i, ""), all += cardTemplateMatches(i, "  ");
    owls += cardTemplateMatches(i, "OWL");
    midnight += cardTemplateMatches(i, "violet");
    misses += cardTemplateMatches(i, "zzzz");
  }
  CHECK(all == 2 * cardTemplates() && owls == 6 && midnight >= 3 && misses == 0);
  int firstTokens = 0;
  while (cardTemplate(firstTokens).kind != CardKind::Tokens) firstTokens++;
  CHECK(cardTemplateMatches(firstTokens, "tokens") && cardTemplateMatches(firstTokens, "counter") && !cardTemplateMatches(0, "tokens"));
  CHECK(contrastRatio(0x000000, 0xFFFFFF) > 20.9 && contrastRatio(0xFFFFFF, 0xFFFFFF) == 1.0);
  CHECK(std::string(cardKindName(CardKind::Contact)) == "Business card" && cardDesigns(CardKind::Link) == 1 && cardDesigns(CardKind::Owl) == 3);
}

static void pointerTests() {
  float c = 0;
  CHECK(pointerSteps(0.05f, 0.01f, 1100, c) == 0 && pointerSteps(-0.1f, 0.01f, 1100, c) == 0);  // at rest
  int total = 0;
  for (int i = 0; i < 100; i++) total += pointerSteps(0.3f, 0.01f, 1100, c);  // a gentle lean for a second
  CHECK(total > 15 && total < 80);
  c = 0;
  int quick = 0;
  for (int i = 0; i < 100; i++) quick += pointerSteps(1.0f, 0.01f, 1100, c);
  CHECK(quick >= 1090 && quick <= 1100);  // full lean: about the top speed
  c = 0;
  CHECK(pointerSteps(-1.0f, 0.01f, 1100, c) < 0 && pointerSteps(5.0f, 0.5f, 1100, c) == 127);  // sign, and the byte limit
  c = 0;
  int notches = 0;
  for (int i = 0; i < 100; i++) notches += pointerSteps(1.0f, 0.01f, 14, c);
  CHECK(notches >= 13 && notches <= 14);  // the wheel turns about 14 times a second at most
  c = 0;
  CHECK(pointerSteps(0.5f, 0, 1100, c) == 0);
}

// Play mode: every object with every move, as a game pad and as keys.
static void controllerTests() {
  {  // as swipes, a flick drags its own way, and a bat swing drags up: it used to send nothing
    int x = 0, y = 0;
    CHECK(flickDrag(Flick::Hit, x, y) && x == 0 && y < 0);
    CHECK(flickDrag(Flick::Up, x, y) && x == 0 && y < 0);
    CHECK(flickDrag(Flick::Down, x, y) && x == 0 && y > 0);
    CHECK(flickDrag(Flick::Left, x, y) && x < 0 && y == 0);
    CHECK(flickDrag(Flick::Right, x, y) && x > 0 && y == 0);
    CHECK(!flickDrag(Flick::None, x, y) && !flickDrag(Flick::SpinLeft, x, y));
  }
  // Nobody picks how it is sent: a mouse is a mouse, drag games are swiped, the rest are a pad where one is heard.
  CHECK(playOutputFor(PlayObject::Mouse, false) == PlayOutput::Mouse);
  CHECK(playOutputFor(PlayObject::Mouse, true) == PlayOutput::Mouse);
  for (PlayObject o : {PlayObject::Cue, PlayObject::Runner}) CHECK(playOutputFor(o, false) == PlayOutput::Swipe);
  for (PlayObject o : {PlayObject::Wheel, PlayObject::Board, PlayObject::Paddle, PlayObject::Plane}) {
    CHECK(playOutputFor(o, false) == PlayOutput::Pad);
    CHECK(playOutputFor(o, true) == PlayOutput::Swipe);  // an iPhone ignores a game pad
  }
  {  // the touchpad: still is still, a slow finger is not lost, a quick one goes further per pixel
    // Steps for a swipe of `pixels` at `speed` pixels a second, looked at every `every` ms.
    auto swipe = [](int pixels, float speed, int every) {
      PadPointer p;
      int total = 0, seen = 0;
      for (uint32_t ms = every; seen < pixels; ms += every) {
        int at = (int)(speed * ms / 1000);
        if (at > pixels) at = pixels;
        int x, y;
        p.move(at - seen, 0, 1000 + ms, x, y);
        CHECK(y == 0);
        seen = at, total += x;
      }
      return total;
    };
    int slow = swipe(20, 40, 12), quick = swipe(200, 600, 12);
    CHECK(slow >= 38 && slow <= 60);  // about two steps for a pixel: small things can be hit
    CHECK(quick >= 1500);             // one swipe goes most of the way across a screen
    int often = swipe(200, 600, 5), seldom = swipe(200, 600, 25);
    CHECK(abs(often - quick) < quick / 5 && abs(seldom - quick) < quick / 5);  // how often we look does not matter
    PadPointer a, b;
    int x, y, bx, by;
    a.move(0, 0, 10, x, y);
    CHECK(x == 0 && y == 0);
    a.move(-6, 0, 1000, x, y), b.move(6, 0, 1000, bx, by);
    CHECK(x < 0 && x == -bx);
    a.move(4, 4, 2000, x, y);
    CHECK(x == y && x > 0);  // a slanted swipe stays straight
    CHECK(padTap(0, 0, 80) && padTap(6, -5, 200));
    CHECK(!padTap(20, 0, 100) && !padTap(0, 0, 600));  // a slide or a long rest is not a click
  }

  const Flick moves[] = {Flick::None, Flick::Up,       Flick::Down,      Flick::Left,
                         Flick::Right, Flick::SpinLeft, Flick::SpinRight, Flick::Hit};
  auto buttons = [](PlayState s, PlayObject o, Flick f) {
    uint8_t r[PAD_REPORT];
    padReport(s, o, f, r);
    return r[0] | r[1] << 8;
  };
  PlayState still;
  still.steer = 0.05f, still.tilt = -0.05f;  // a resting hand
  for (int o = 0; o < (int)PlayObject::COUNT; o++) {
    uint8_t pad[PAD_REPORT];
    padReport(still, (PlayObject)o, Flick::None, pad);
    for (int i = 0; i < PAD_REPORT; i++) CHECK(pad[i] == 0);  // at rest nothing is sent, so nothing creeps
    for (Flick f : moves) {  // everything at once stays in range
      PlayState all;
      all.steer = all.tilt = all.spin = 1, all.power = 1;
      all.a = all.b = all.touch = all.drawing = true;
      padReport(all, (PlayObject)o, f, pad);
      for (int i = 2; i < PAD_REPORT; i++) CHECK((int8_t)pad[i] >= -127);
    }
  }
  auto stick = [](PlayState s, PlayObject o, Flick f, int axis) {
    uint8_t r[PAD_REPORT];
    padReport(s, o, f, r);
    return (int)(int8_t)r[axis];
  };
  PlayState s;
  s.steer = 1;
  CHECK(stick(s, PlayObject::Wheel, Flick::None, 2) == 127 && stick(s, PlayObject::Runner, Flick::None, 2) == 0);
  s = PlayState();
  CHECK(stick(s, PlayObject::Runner, Flick::Up, 3) == -127 && stick(s, PlayObject::Runner, Flick::Left, 2) == -127);
  CHECK(buttons(s, PlayObject::Board, Flick::Up) == 1 && buttons(s, PlayObject::Board, Flick::SpinRight) == 128);
  CHECK(buttons(s, PlayObject::Paddle, Flick::Hit) == 1 && buttons(s, PlayObject::Plane, Flick::Left) == 16);
  s.drawing = true, s.power = 0.5f;
  CHECK(buttons(s, PlayObject::Cue, Flick::None) == 0 && stick(s, PlayObject::Cue, Flick::None, 4) == 63);
  s.drawing = false, s.spin = -0.8f;  // let go with a twist: the shot and its spin
  CHECK(buttons(s, PlayObject::Cue, Flick::Hit) == 1 && stick(s, PlayObject::Cue, Flick::Hit, 5) < -90);
}

// What the panel shows after a block is flushed through the row memory; returns the rows sent.
static int flushRows(SentRows& sent, std::vector<uint16_t>& panel, const std::vector<uint16_t>& block, int x, int y, int w) {
  int h = block.size() / w, rows = 0, first, count;
  for (int from = 0; sent.next(block.data(), x, y, w, h, from, first, count); from = first + count) {
    for (int row = first; row < first + count; row++)
      std::copy(block.begin() + row * w, block.begin() + (row + 1) * w, panel.begin() + (y + row) * 320 + x);
    rows += count;
  }
  return rows;
}
static void rowsSentOnce() {
  SentRows sent;
  std::vector<uint16_t> panel(320 * 240), block(320 * 24, 0x1234);
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 24);
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 0);
  block[5 * 320 + 319] ^= 1;  // the last pixel of one row
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 1);
  block[2 * 320] ^= 0x8000, block[2 * 320 + 2] ^= 0x8000;  // two that could cancel out
  block[9 * 320] ^= 0x8000;
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 2);
  std::vector<uint16_t> small(7 * 3, 0x5555);  // part of those rows drawn over: the whole ones have to go again
  CHECK(flushRows(sent, panel, small, 11, 30, 7) == 3);
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 3);
  sent.forget();
  CHECK(flushRows(sent, panel, block, 0, 24, 320) == 24);

  // Any mix of blocks leaves the panel exactly as sending everything would.
  std::vector<uint16_t> whole = panel;
  srand(7);
  for (int i = 0; i < 20000; i++) {
    int w = 1 + rand() % 320, h = 1 + rand() % 24, x = rand() % (321 - w), y = rand() % (241 - h);
    if (rand() % 2) x = 0, w = 320, y = y / 24 * 24, h = 24;
    std::vector<uint16_t> b(w * h, rand() % 3);
    if (rand() % 3 == 0) b[rand() % b.size()] = rand();
    flushRows(sent, panel, b, x, y, w);
    for (int row = 0; row < h; row++) std::copy(b.begin() + row * w, b.begin() + (row + 1) * w, whole.begin() + (y + row) * 320 + x);
    if (panel != whole) {
      CHECK(!"the panel differs");
      break;
    }
  }
}

static void smallBlocks() {
  std::vector<uint64_t> room(SmallBlocks::SLAB * 6 * SmallBlocks::LARGEST / SmallBlocks::STEP / 8);
  SmallBlocks pool;
  CHECK(!pool.take(8));  // nothing to hand out yet
  pool.begin(room.data(), room.size() * 8);
  void* a = pool.take(20);
  CHECK(a && pool.owns(a) && pool.room(a) == 32 && (uintptr_t)a % 8 == 0);
  CHECK(!pool.take(0) && !pool.take(SmallBlocks::LARGEST + 1) && !pool.owns(&pool));
  pool.give(a);
  CHECK(pool.take(32) == a);  // the last one given back is the next one taken
  pool.give(a);

  // Blocks never overlap, and a full pool says so and recovers.
  struct Held {
    uint8_t* p;
    size_t n;
    uint8_t mark;
  };
  std::vector<Held> held;
  int refused = 0;
  srand(3);
  for (int i = 0; i < 200000; i++) {
    if (rand() % 100 < (i / 20000 % 2 ? 40 : 60)) {
      size_t n = 1 + rand() % SmallBlocks::LARGEST;
      uint8_t* p = (uint8_t*)pool.take(n);
      if (!p) {
        refused++;
        continue;
      }
      memset(p, i & 255, n);
      held.push_back({p, n, (uint8_t)(i & 255)});
    } else if (!held.empty()) {
      size_t k = rand() % held.size();
      Held h = held[k];
      if (!std::all_of(h.p, h.p + h.n, [&](uint8_t v) { return v == h.mark; })) {
        CHECK(!"a block was written over");
        return;
      }
      pool.give(h.p);
      held[k] = held.back(), held.pop_back();
    }
  }
  CHECK(refused > 0);
}

static void edgeLight() {
  using namespace edge;
  bool seen[AROUND] = {};
  for (int y = 0; y < H; y++)
    for (int x = 0; x < W; x++) {
      Spot s = spot(x, y);
      bool band = x < BAND || y < BAND || x >= W - BAND || y >= H - BAND;
      if (!band && s.strength) CHECK(!"light outside the band that is drawn");
      if (s.strength != spot(W - 1 - x, y).strength || s.strength != spot(x, H - 1 - y).strength) CHECK(!"lopsided");
      if (band) seen[s.around] = true;
    }
  CHECK(std::all_of(seen, seen + AROUND, [](bool v) { return v; }));
  CHECK(spot(160, 0).strength == FULL && spot(160, DEPTH).strength == 0 && spot(0, 0).strength == FULL);
  CHECK(spot(160, 0).around == 0 && spot(319, 120).around == 64 && spot(160, 239).around == 127);

  CHECK(mix(0x1234, 0xFFFF, 0) == 0x1234 && mix(0x1234, 0xABCD, FULL) == 0xABCD);

  Ring r, next;
  Sound quiet, loud, half, beat;
  loud.voice = 1, half.voice = 0.5f, beat.bass = 0.8f, beat.treble = 0.3f, beat.loud = 1;
  for (float& p : beat.pulse) p = 0.5f;
  const Hues hues = huesOf(0xF0342B);
  CHECK(!ring(Look::None, 0, hues, quiet, r));
  for (Look look : {Look::Yes, Look::No, Look::News}) {  // these end, and are dark by then, so nothing jumps
    float last = 0;
    for (float t = 0; ring(look, t, hues, quiet, r); t += 0.01f) {
      last = t;
      for (int i = 0; i < AROUND; i++)
        if (abs(r.strength[i] - r.strength[(i + 1) % AROUND]) > 5) CHECK(!"a hard edge");
    }
    CHECK(last > 0.5f && last < 2);
    ring(look, last, hues, quiet, r);
    CHECK(*std::max_element(r.strength, r.strength + AROUND) <= 3);
  }
  for (Look look : {Look::Work, Look::Ask, Look::Voice, Look::Music, Look::Calm}) {  // these go on, begin dark, and move smoothly
    CHECK(ring(look, 600, hues, loud, r));
    CHECK(ring(look, 0, hues, quiet, r) && *std::max_element(r.strength, r.strength + AROUND) == 0);
    for (float t = 1; t < 6; t += 1 / 30.0f) {
      ring(look, t, hues, half, r), ring(look, t + 1 / 30.0f, hues, half, next);
      for (int i = 0; i < AROUND; i++) {
        if (abs(r.strength[i] - next.strength[i]) > (look == Look::Music ? 9 : 4)) CHECK(!"it jumps in time");  // a beat is quick
        if (abs(r.strength[i] - r.strength[(i + 1) % AROUND]) > 3) CHECK(!"it has a seam");
      }
    }
  }
}

static std::string program;
static bool toProgram(const uint8_t* data, size_t len) {
  program.append((const char*)data, len);
  return true;
}
static bool turnDown(const uint8_t*, size_t) { return false; }

// Whatever sizes the pieces of an update come in, the program and its seal come apart in the same place.
static void updateSeals() {
  std::string body;
  for (int i = 0; i < 1000; i++) body += (char)(i * 7);
  const std::string mark = "OWLYSIG1", signature(64, 'S');
  const struct {
    std::string file, wanted;
    bool sealed;
  } files[] = {{body + mark + signature, body, true},
               {body, body, false},
               {body + "OWLYSIG2" + signature, body + "OWLYSIG2" + signature, false},
               {body + mark + signature + "x", body + mark + signature + "x", false},
               {mark + signature + body, mark + signature + body, false},
               {mark + signature, "", true},
               {"short", "short", false},
               {"", "", false}};
  for (const auto& f : files)
    for (size_t piece : {1, 7, 71, 72, 73, 500, 2048}) {
      UpdateSeal seal;
      seal.start();
      program.clear();
      bool sealed = !f.sealed;
      for (size_t at = 0; at < f.file.size(); at += piece)
        CHECK(seal.feed((const uint8_t*)f.file.data() + at, std::min(piece, f.file.size() - at), toProgram));
      CHECK(seal.finish(toProgram, sealed));
      CHECK(sealed == f.sealed && program == f.wanted);
      if (sealed) CHECK(memcmp(seal.signature(), signature.data(), 64) == 0);
    }
  UpdateSeal seal;
  bool sealed;
  seal.start();
  CHECK(!seal.feed((const uint8_t*)body.data(), body.size(), turnDown));
  seal.start();
  CHECK(seal.feed((const uint8_t*)body.data(), 10, turnDown) && !seal.finish(turnDown, sealed));
}

static void typedCommands() {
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

// Each piece gets memory of its own size, so that reading past its end is caught.
static void hear(PhoneReply& reply, const std::string& bytes, size_t piece) {
  for (size_t at = 0; at < bytes.size(); at += piece) {
    std::vector<uint8_t> part(bytes.begin() + at, bytes.begin() + std::min(at + piece, bytes.size()));
    reply.add(part.data(), part.size());
  }
}

static void phoneMessages() {
  auto field = [](char id, const std::string& text) {
    return std::string(1, id) + (char)(text.size() & 255) + (char)(text.size() >> 8) + text;
  };
  const uint8_t ringing[] = {0, 0x1C, 1, 1, 0x78, 0x56, 0x34, 0x92};
  PhoneEvent event;
  CHECK(phoneEvent(ringing, 8, event) && event.uid == 0x92345678 && event.category == 1);
  CHECK(event.preexisting && event.canAccept && event.canDecline && !event.removed);
  CHECK(!phoneEvent(ringing, 7, event));

  const std::string body(300, 'b');
  const std::string whole = std::string("\0\x07\0\0\0", 5) + field(0, "com.example.chat") + field(1, "Ada") + field(3, body) +
                            field(5, "20260102T030405");
  for (size_t piece : {size_t(1), size_t(20), whole.size()}) {
    PhoneReply reply;
    PhoneNote note;
    hear(reply, whole.substr(0, whole.size() - 1), piece);
    CHECK(!reply.note(7, note));
    hear(reply, whole.substr(whole.size() - 1), 1);
    CHECK(reply.note(7, note) && note.app == "com.example.chat" && note.title == "Ada" && note.body == body);
    CHECK(note.date == "20260102T030405" && !reply.note(8, note));  // another message's answer
    reply.start();
    CHECK(!reply.note(7, note));
  }

  PhoneReply reply;
  std::string name;
  hear(reply, std::string("\x01") + "com.example.chat" + '\0' + field(0, "Chat"), 9);
  CHECK(reply.appName("com.example.chat", name) && name == "Chat");
  CHECK(!reply.appName("com.example.mail", name) && !reply.appName(std::string(2000, 'x'), name));

  srand(5);  // anything at all, and real replies with bytes changed
  for (int round = 0; round < 50000; round++) {
    std::string bytes = whole;
    if (round % 2) bytes = std::string(rand() % 1200, (char)rand());
    for (int k = rand() % 6; k > 0 && !bytes.empty(); k--) bytes[rand() % std::min<size_t>(bytes.size(), 40)] = (char)rand();
    PhoneReply any;
    PhoneNote note;
    hear(any, bytes, 1 + rand() % 400);
    if (any.note(7, note)) CHECK(note.app.size() + note.title.size() + note.body.size() + note.date.size() < 900);
    any.appName("com.example.chat", name);
  }
}

int main() {
  phoneMessages();
  typedCommands();
  edgeLight();
  smallBlocks();
  rowsSentOnce();
  controllerTests();
  textFitTests();
  colourTests();
  updateSeals();
  appTones();
  sideLights();
  lightsInSaver();
  bubbleCloud();
  musicTests();
  cardTests();
  pointerTests();
  petRules();
  friendCards();
  scriptText();
  noteText();
  rhythm();
  owlMoods();
  calculator();
  folderLayout();
  translations();
  usageBars();
  beatFinder();
  screenshotPng();
  weatherWords();
  moodsOfTheBody();
  awayDays();
  dates();
  printf("%s\n", failures ? "tests failed" : "all tests passed");
  return failures != 0;
}

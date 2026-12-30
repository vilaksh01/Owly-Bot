// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/lang.h"

#include <stdio.h>
#include <string.h>

#include "test/check.h"

// A translation that breaks the screen is worse than none: no duplicates, nothing empty, only letters the
// fonts have, not much longer than the English, and a heading stays a heading.
TEST(translations) {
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

TEST(dates) {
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

TEST(everyLanguageHasAName) {
  for (int a = 0; a < LANGS; a++) {
    CHECK(*langName(a));
    for (int b = 0; b < a; b++) CHECK(strcmp(langName(a), langName(b)));
  }
  CHECK(!strcmp(langName(-1), langName(0)) && !strcmp(langName(LANGS), langName(0)));
}

TEST(nonsenseIsNotTranslated) {
  CHECK(tr(nullptr, LANG_DE) == nullptr && !*tr("", LANG_DE));
  CHECK(!strcmp(trRow(0, -1), trEnglish(0)) && !strcmp(trRow(0, LANGS), trEnglish(0)));
  CHECK(!strcmp(monthShort(-1, LANG_EN), monthShort(0, LANG_EN)) && !strcmp(monthShort(12, LANG_EN), monthShort(11, LANG_EN)));
}

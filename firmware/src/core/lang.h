// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The words on Owly's screens in other languages. English is what the code says; tr() swaps it for
// the chosen language, and shows the English when there is no translation. No hardware here, so it
// can be tested on a computer. Latin, Chinese, Japanese and Korean for now (see docs/LANGUAGES.md).
#pragma once
#include <stdint.h>

enum Lang : uint8_t { LANG_EN, LANG_ES, LANG_FR, LANG_DE, LANG_PT, LANG_FIL, LANG_ID, LANG_ZH, LANG_JA, LANG_KO, LANGS };

const char* langName(int lang);  // in its own language: "Español"
const char* tr(const char* english, int lang);

// For tests: how many words are translated, and the English and translation of one.
int trCount();
const char* trEnglish(int row);
const char* trRow(int row, int lang);

// Dates in the chosen language: "Tuesday, 22 December" or "12月22日 火曜日". `weekday` counts from Sunday = 0,
// `month` from January = 0, as in struct tm.
enum DateStyle : uint8_t { DATE_LONG, DATE_SHORT, DATE_WEEKDAY, DATE_WEEKDAY_SHORT };
// Weekday and day with month, "Tue 22 Dec"; DATE_WEEKDAY alone is "Tue", DATE_SHORT is "22 Dec".
int dateText(char* out, int size, DateStyle style, int weekday, int day, int month, int lang);
const char* monthShort(int month, int lang);  // for the clock editor

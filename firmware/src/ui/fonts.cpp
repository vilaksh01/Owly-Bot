// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/fonts.h"
#include "ui/emoji.h"

#include "core/lang.h"

LV_FONT_DECLARE(owly_latin_12)
LV_FONT_DECLARE(owly_latin_14)
LV_FONT_DECLARE(owly_latin_16)
LV_FONT_DECLARE(owly_latin_20)
LV_FONT_DECLARE(owly_zh_12)
LV_FONT_DECLARE(owly_zh_14)
LV_FONT_DECLARE(owly_zh_16)
LV_FONT_DECLARE(owly_zh_20)
LV_FONT_DECLARE(owly_ja_12)
LV_FONT_DECLARE(owly_ja_14)
LV_FONT_DECLARE(owly_ja_16)
LV_FONT_DECLARE(owly_ja_20)
LV_FONT_DECLARE(owly_ko_12)
LV_FONT_DECLARE(owly_ko_14)
LV_FONT_DECLARE(owly_ko_16)
LV_FONT_DECLARE(owly_ko_20)
LV_FONT_DECLARE(owly_ko_common_16)

lv_font_t owlyFont12, owlyFont14, owlyFont16, owlyFont20;

enum { SIZES = 4, SCRIPTS = 3 };  // Chinese, Japanese, Korean
static lv_font_t latin[SIZES], script[SCRIPTS][SIZES], koreanCommon, chinese, hebrewArabic;

// The built-in fonts are read-only, so each link of the chain is a copy in RAM. Letters are looked up
// down the chain: Montserrat, accented Latin, the chosen language's words, the other two languages'
// words (the Language list shows all three), everyday Korean, common Chinese, Arabic and Hebrew, pictures.
void fontsBegin() {
  hebrewArabic = lv_font_dejavu_16_persian_hebrew;
  chinese = lv_font_source_han_sans_sc_16_cjk;
  chinese.fallback = &hebrewArabic;
  koreanCommon = owly_ko_common_16;
  koreanCommon.fallback = &chinese;
  const lv_font_t* words[SCRIPTS][SIZES] = {{&owly_zh_12, &owly_zh_14, &owly_zh_16, &owly_zh_20},
                                            {&owly_ja_12, &owly_ja_14, &owly_ja_16, &owly_ja_20},
                                            {&owly_ko_12, &owly_ko_14, &owly_ko_16, &owly_ko_20}};
  for (int s = 0; s < SCRIPTS; s++)
    for (int i = 0; i < SIZES; i++) script[s][i] = *words[s][i];
  const lv_font_t* base[] = {&lv_font_montserrat_12, &lv_font_montserrat_14, &lv_font_montserrat_16, &lv_font_montserrat_20};
  const lv_font_t* extra[] = {&owly_latin_12, &owly_latin_14, &owly_latin_16, &owly_latin_20};
  lv_font_t* out[] = {&owlyFont12, &owlyFont14, &owlyFont16, &owlyFont20};
  for (int i = 0; i < SIZES; i++) {
    latin[i] = *extra[i];
    *out[i] = *base[i];
    out[i]->fallback = &latin[i];
  }
  fontsChoose(0);
}

// The chosen language's own letters first: Chinese and Japanese share characters that are drawn differently.
void fontsChoose(int lang) {
  int first = lang == LANG_ZH ? 0 : lang == LANG_JA ? 1 : lang == LANG_KO ? 2 : -1;
  int order[SCRIPTS], n = 0;
  if (first >= 0) order[n++] = first;
  for (int s = 0; s < SCRIPTS; s++)
    if (s != first) order[n++] = s;
  for (int i = 0; i < SIZES; i++) {
    latin[i].fallback = &script[order[0]][i];
    for (int k = 0; k < SCRIPTS; k++) script[order[k]][i].fallback = k + 1 < SCRIPTS ? &script[order[k + 1]][i] : &koreanCommon;
  }
}

void fontsAppend(const lv_font_t* last) { hebrewArabic.fallback = last; }

bool fontsDraw(uint32_t cp) {
  if (emojiKnown(cp)) return true;
  lv_font_glyph_dsc_t glyph;
  return cp >= 0xA0 && cp < 0x10000 && lv_font_get_glyph_dsc(&owlyFont14, &glyph, cp, 0) && !glyph.is_placeholder && glyph.box_w;
}

// SPDX-License-Identifier: Apache-2.0
#include "ui/fonts.h"

LV_FONT_DECLARE(owly_latin_12)
LV_FONT_DECLARE(owly_latin_14)
LV_FONT_DECLARE(owly_latin_16)
LV_FONT_DECLARE(owly_latin_20)

lv_font_t owlyFont12, owlyFont14, owlyFont16, owlyFont20;

// The built-in fonts are read-only, so each link of the chain is a copy in RAM.
void fontsBegin() {
  static lv_font_t hebrewArabic, chinese, latin[4];
  hebrewArabic = lv_font_dejavu_16_persian_hebrew;
  chinese = lv_font_source_han_sans_sc_16_cjk;
  chinese.fallback = &hebrewArabic;
  const lv_font_t* base[] = {&lv_font_montserrat_12, &lv_font_montserrat_14, &lv_font_montserrat_16,
                             &lv_font_montserrat_20};
  const lv_font_t* extra[] = {&owly_latin_12, &owly_latin_14, &owly_latin_16, &owly_latin_20};
  lv_font_t* out[] = {&owlyFont12, &owlyFont14, &owlyFont16, &owlyFont20};
  for (int i = 0; i < 4; i++) {
    latin[i] = *extra[i];
    latin[i].fallback = &chinese;
    *out[i] = *base[i];
    out[i]->fallback = &latin[i];
  }
}

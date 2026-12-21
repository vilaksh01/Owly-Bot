// SPDX-License-Identifier: Apache-2.0
// The interface font in four sizes, each able to fall back to other alphabets: accented Latin,
// Cyrillic and Vietnamese (src/fonts, Montserrat, SIL OFL), then common Chinese, then Arabic,
// Persian and Hebrew (both built into LVGL). Scripts that need shaping, such as Hindi or Thai,
// are not supported.
#pragma once
#include <lvgl.h>

extern lv_font_t owlyFont12, owlyFont14, owlyFont16, owlyFont20;
void fontsBegin();  // before the first screen is built

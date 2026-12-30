// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The interface font in four sizes, each able to fall back to other alphabets: accented Latin,
// Cyrillic and Vietnamese (src/ui/fonts, Montserrat, SIL OFL), the Chinese, Japanese and Korean
// words of the screens (made by tools/make_fonts.py from Noto Sans CJK, SIL OFL), common Chinese, then
// Arabic, Persian and Hebrew (built into LVGL). Scripts that need shaping, such as Hindi or Thai,
// are not supported.
#pragma once
#include <lvgl.h>

extern lv_font_t owlyFont12, owlyFont14, owlyFont16, owlyFont20;
void fontsBegin();  // before the first screen is built
void fontsChoose(int lang);  // after a language is chosen: its letters first
void fontsAppend(const lv_font_t* last);  // what to try when nothing has the letter: the emoji
bool fontsDraw(uint32_t codepoint);  // whether there is a picture of this character, or an emoji

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Emoji are small pictures, not letters. This finds them for any text that has one in it and for the
// keypad. The pictures are in assets/emoji.bin (see tools/make_emoji.py).
#pragma once
#include <lvgl.h>
#include <stdint.h>

void emojiBegin();
bool emojiKnown(uint32_t codePoint);
int emojiCount();
uint32_t emojiAt(int i);  // the code point of the i-th as the keypad offers them: faces first
bool hasEmoji(const char* utf8);
// The font to use for text that may hold emoji (every font ends its chain with the pictures).
const lv_font_t* withEmoji(const lv_font_t* base);
// A character as UTF-8 (up to four bytes and an end), for a key on the keypad.
void emojiEncode(uint32_t codePoint, char out[5]);

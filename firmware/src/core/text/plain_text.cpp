// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/plain_text.h"

static bool (*known)(uint32_t) = nullptr;
void plainBegin(bool (*drawable)(uint32_t)) { known = drawable; }

// The character that starts at `i`, and how many bytes it takes. 0 when the text stops in the middle of one.
static uint32_t characterAt(const String& in, size_t i, int& bytes) {
  uint8_t c = in[i];
  bytes = c < 0x80 ? 1 : (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
  if (i + bytes > in.length()) return bytes = 0;
  uint32_t cp = bytes == 1 ? c : c & (0x7F >> bytes);
  for (int k = 1; k < bytes; k++) cp = cp << 6 | ((uint8_t)in[i + k] & 0x3F);
  return cp;
}

// Typographic marks as the ones on a keyboard, or null.
static const char* plainMark(uint32_t cp) {
  switch (cp) {
    case 0x2018: case 0x2019: return "'";
    case 0x201C: case 0x201D: return "\"";
    case 0x2013: case 0x2014: return "-";
    case 0x2026: return "...";
    case '\n': case '\t': return " ";
    default: return nullptr;
  }
}

static bool drawable(uint32_t cp) { return cp < 127 ? cp >= 32 : known && known(cp); }

// Text from a phone or computer, cut to `maxLen` characters. What the fonts cannot draw (most emoji,
// direction marks, scripts that need shaping) is left out; the emoji it has pictures for stay.
String plain(const String& in, size_t maxLen) {
  String out;
  out.reserve(min((size_t)in.length(), maxLen));
  size_t shown = 0;
  for (size_t i = 0; i < in.length() && shown < maxLen;) {
    int n;
    uint32_t cp = characterAt(in, i, n);
    if (!n) break;
    if (const char* mark = plainMark(cp)) out += mark, shown++;
    else if (drawable(cp)) out += in.substring(i, i + n), shown++;
    i += n;
  }
  out.trim();
  return out.length() || !in.length() ? out : String("(emoji or other script)").substring(0, maxLen);
}

String deviceName(const String& in) {
  String name = plain(in, 40);
  int owner = name.indexOf("'s ");
  if (owner >= 0) name = name.substring(owner + 3);
  // Host names have no spaces or apostrophes: "Sams-MacBook-Pro-2".
  for (const char* kind : {"-MacBook", "-Mac-", "-iMac", "-iPad", "-iPhone"}) {
    int at = name.indexOf(kind);
    if (at >= 0) {
      name = name.substring(at + 1);
      name.replace('-', ' ');
      if (name.length() > 2 && isdigit(name[name.length() - 1]) && name[name.length() - 2] == ' ')
        name.remove(name.length() - 2);  // the "2" a second machine of the same name gets
      break;
    }
  }
  return plain(name, 16);
}

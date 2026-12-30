// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/note_text.h"

#include <stdlib.h>

#include <string.h>

std::string noteFileName(const std::string& text) {
  std::string out;
  size_t from = text.find_first_not_of(" \t\r\n#-*>");  // past Markdown marks
  for (size_t i = from; i != std::string::npos && i < text.size() && text[i] != '\n'; i++) {
    unsigned char c = text[i];
    // what no computer, or Obsidian, accepts in a file name
    if (c < 32 || strchr("/\\:*?\"<>|#^[]", c)) continue;
    if (c == '.' && out.empty()) continue;
    out += (char)c;
    if (out.size() >= 40) break;
  }
  // do not leave half a character at the cut
  size_t lead = out.size();
  while (lead && ((unsigned char)out[lead - 1] & 0xC0) == 0x80) lead--;
  if (lead && (unsigned char)out[lead - 1] >= 0xC0) {
    unsigned char first = out[lead - 1];
    size_t needs = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
    if (out.size() - (lead - 1) < needs) out.erase(lead - 1);
  }
  while (!out.empty() && (out.back() == ' ' || out.back() == '.')) out.pop_back();
  return (out.empty() ? "Note" : out) + ".md";
}

bool noteNameSafe(const std::string& name) {
  if (name.size() < 4 || name.size() > 64 || name[0] == '.') return false;
  if (name.compare(name.size() - 3, 3, ".md")) return false;
  for (unsigned char c : name)
    if (c < 32 || c == '/' || c == '\\') return false;
  return true;
}

uint32_t textHash(const std::string& text) {
  uint32_t h = 2166136261u;
  for (unsigned char c : text) h = (h ^ c) * 16777619u;
  return h;
}

// half: 0 am, 1 pm, -1 neither. -1 when there is no such time.
static int minutesOf(int hour, int minute, int half) {
  if (minute > 59 || hour > 23 || (half >= 0 && (hour < 1 || hour > 12))) return -1;
  if (half >= 0) hour = hour % 12 + half * 12;
  return hour * 60 + minute;
}

int parseClock(const std::string& typed) {
  std::string digits;
  int half = -1, before = -1;  // 0 am, 1 pm; `before` = digits ahead of the separator
  for (char c : typed) {
    if (c >= '0' && c <= '9') digits += c;
    else if (c == ':' || c == '.' || c == ',') before = digits.size();
    else if (c == 'a' || c == 'A') half = 0;
    else if (c == 'p' || c == 'P') half = 1;
    else if (c != ' ' && c != 'm' && c != 'M') return -1;
  }
  if (digits.empty() || digits.size() > 4) return -1;
  if (before < 0) before = digits.size() <= 2 ? digits.size() : digits.size() - 2;
  if (before < 1 || before > 2 || digits.size() - before > 2) return -1;
  return minutesOf(atoi(digits.substr(0, before).c_str()), atoi(digits.substr(before).c_str()), half);
}

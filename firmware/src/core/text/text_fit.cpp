// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/text_fit.h"

static bool continuation(unsigned char c) { return (c & 0xC0) == 0x80; }

// How good a place to end a line is, 0 best: after a space, then an @ (an address reads best as name@ then the
// domain), a slash, a comma or a hyphen; between two letters of a script that has no spaces (Chinese, Japanese);
// -1 where a line may not end.
static int breakRank(const std::string& t, size_t i) {  // i is the index of the last byte of a character
  unsigned char c = (unsigned char)t[i];
  if (c == ' ') return 0;
  if (c == '@') return 1;
  if (c == '/') return 2;
  if (c == ',') return 3;
  if (c == '-') return 4;
  size_t next = i + 1;
  if (next >= t.size()) return 0;
  unsigned char n = (unsigned char)t[next];
  bool wide = n >= 0xE3 && n <= 0xED;  // the blocks of Chinese, Japanese and Korean letters
  return wide && continuation(c) ? 5 : -1;
}

static std::string trimEnd(std::string s) {
  while (!s.empty() && s.back() == ' ') s.pop_back();
  return s;
}

// Where to end the line: the longest start of `t` that fits, ending where a line may end; but at a better place
// (a space, an @) if that is not much shorter. 0 if nothing fits. With `anywhere`, any letter will do.
static size_t longestFitting(const std::string& t, int width, const TextWidth& measure, bool anywhere) {
  size_t longest = 0, preferred = 0;
  int rank = 99;
  for (size_t i = 0; i < t.size(); i++) {
    if (i + 1 < t.size() && continuation((unsigned char)t[i + 1])) continue;  // not in the middle of a letter
    if (measure(trimEnd(t.substr(0, i + 1))) > width) break;
    int r = breakRank(t, i);
    if (!anywhere && r < 0) continue;
    longest = i + 1;
    if (r >= 0 && r <= rank) rank = r, preferred = i + 1;
  }
  return preferred && preferred * 100 >= longest * 45 ? preferred : longest;
}

// For text that must go on two lines: the place to break that makes the two lines most alike in width, so a number
// reads "+44 20" and "7946 0000", not "+44 20 7946" and "0000". 0 if no break puts the whole of it on two lines.
static size_t balancedBreak(const std::string& t, int width, const TextWidth& measure) {
  size_t best = 0;
  int bestWidest = 1 << 30, bestRank = 99;
  for (size_t i = 0; i + 1 < t.size(); i++) {
    if (continuation((unsigned char)t[i + 1])) continue;
    int rank = breakRank(t, i);
    if (rank < 0 || rank > 4) continue;  // a space, @, slash, comma or hyphen
    std::string head = trimEnd(t.substr(0, i + 1)), tail = t.substr(i + 1);
    while (!tail.empty() && tail[0] == ' ') tail.erase(0, 1);
    int a = measure(head), b = measure(tail);
    if (a > width || b > width || tail.empty()) continue;
    int widest = a > b ? a : b;
    if (widest < bestWidest || (widest == bestWidest && rank < bestRank)) best = i + 1, bestWidest = widest, bestRank = rank;
  }
  return best;
}

Fitted fitLines(const std::string& text, int width, int maxLines, const TextWidth& measure) {
  Fitted out;
  std::string rest = text;
  while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
  while ((int)out.lines.size() < maxLines && !rest.empty()) {
    bool last = (int)out.lines.size() == maxLines - 1;
    if (measure(rest) <= width) {
      out.lines.push_back(trimEnd(rest));
      rest.clear();
      break;
    }
    size_t take = 0;
    if (!last && maxLines - (int)out.lines.size() == 2) take = balancedBreak(rest, width, measure);  // two lines left: even ones
    if (!take && !last) take = longestFitting(rest, width, measure, false);
    if (!last && !take) take = longestFitting(rest, width, measure, true);  // one long word: cut it, it is that or nothing
    if (last || !take) {                                                      // no room for more lines: end this one with "..."
      std::string head = rest;
      while (!head.empty() && measure(trimEnd(head) + "...") > width) {
        size_t cut = head.size() - 1;
        while (cut && continuation((unsigned char)head[cut])) cut--;
        head.resize(cut);
      }
      out.lines.push_back(trimEnd(head) + "...");
      out.cut = true;
      return out;
    }
    out.lines.push_back(trimEnd(rest.substr(0, take)));
    rest.erase(0, take);
    while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
  }
  return out;
}

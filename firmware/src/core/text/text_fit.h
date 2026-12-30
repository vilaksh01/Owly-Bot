// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Putting a phone number, an address or a name into a column without breaking it where nobody would: at a space,
// after an @ or a slash or a hyphen, never in the middle of a word, and with "..." only when there is no other way.
// No screen here: the caller says how wide a piece of text is, so it is tested with a simple stand-in.
#pragma once
#include <functional>
#include <string>
#include <vector>

typedef std::function<int(const std::string&)> TextWidth;  // pixels

struct Fitted {
  std::vector<std::string> lines;
  bool cut = false;  // the text did not fit in the lines allowed, so the last one ends in "..."
};

Fitted fitLines(const std::string& text, int width, int maxLines, const TextWidth& measure);

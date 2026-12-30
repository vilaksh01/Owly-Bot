// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Editing a script as lines of text. Nothing here touches hardware, so it is tested on a computer.
#pragma once
#include <string>
#include <vector>

typedef std::vector<std::string> Lines;

Lines splitLines(const std::string& text);        // "a\r\nb\n" gives a, b
std::string joinLines(const Lines& lines);        // every line ends with one newline
int indentOf(const std::string& line);            // leading spaces; a tab counts as two
std::string indentAfter(const std::string& line); // the spaces a line typed below this one starts with
std::string scriptFileName(const std::string& typed);  // "My test" -> "My_test.lua"; "" if nothing is left
std::string scriptTitle(const std::string& file);      // "My_test.lua" -> "My test"
// Lua says "name:12: what went wrong". Returns 12 and leaves `what` as the words, or 0.
int errorLine(const std::string& message, const std::string& file, std::string& what);
bool bundledMarker(const std::string& line);      // the first line of an example that updates itself

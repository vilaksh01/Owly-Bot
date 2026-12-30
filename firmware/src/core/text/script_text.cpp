// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/script_text.h"

#include <ctype.h>
#include <stdlib.h>

Lines splitLines(const std::string& text) {
  Lines lines;
  std::string line;
  for (char c : text) {
    if (c == '\n') {
      lines.push_back(line);
      line.clear();
    } else if (c != '\r') {
      line += c;
    }
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

std::string joinLines(const Lines& lines) {
  std::string text;
  for (const std::string& line : lines) text += line + "\n";
  return text;
}

int indentOf(const std::string& line) {
  int spaces = 0;
  for (char c : line) {
    if (c == ' ') spaces++;
    else if (c == '\t') spaces += 2;
    else break;
  }
  return spaces;
}

static bool endsWithWord(const std::string& s, const std::string& word) {
  if (s.size() < word.size() || s.compare(s.size() - word.size(), word.size(), word)) return false;
  if (s.size() == word.size()) return true;
  char before = s[s.size() - word.size() - 1];
  return !isalnum((unsigned char)before) && before != '_';
}

std::string indentAfter(const std::string& line) {
  std::string code = line.substr(0, line.find("--"));  // a comment opens nothing
  while (!code.empty() && isspace((unsigned char)code.back())) code.pop_back();
  bool opens = endsWithWord(code, "then") || endsWithWord(code, "do") || endsWithWord(code, "else") ||
               endsWithWord(code, "repeat") || (!code.empty() && (code.back() == '{' || code.back() == '(')) ||
               (code.find("function") != std::string::npos && !code.empty() && code.back() == ')');
  return std::string(indentOf(line) + (opens ? 2 : 0), ' ');
}

std::string scriptFileName(const std::string& typed) {
  std::string name = typed;
  if (name.size() >= 4 && !name.compare(name.size() - 4, 4, ".lua")) name.resize(name.size() - 4);
  std::string clean;
  for (char c : name) {
    if (isalnum((unsigned char)c) || c == '-') clean += c;
    else if ((c == ' ' || c == '_') && !clean.empty() && clean.back() != '_') clean += '_';
  }
  if (clean.size() > 24) clean.resize(24);
  while (!clean.empty() && clean.back() == '_') clean.pop_back();
  return clean.empty() ? clean : clean + ".lua";
}

std::string scriptTitle(const std::string& file) {
  std::string title = file.substr(0, file.rfind('.'));
  for (char& c : title)
    if (c == '_') c = ' ';
  return title;
}

int errorLine(const std::string& message, const std::string& file, std::string& what) {
  size_t at = message.find(file + ":");
  if (file.empty() || at == std::string::npos) return 0;
  const char* number = message.c_str() + at + file.size() + 1;
  char* end = nullptr;
  long line = strtol(number, &end, 10);
  if (end == number || *end != ':' || line <= 0) return 0;
  what = end + (end[1] == ' ' ? 2 : 1);
  size_t eol = what.find('\n');
  if (eol != std::string::npos) what.resize(eol);
  return (int)line;
}

bool bundledMarker(const std::string& line) { return line.compare(0, 16, "-- owly:bundled ") == 0; }

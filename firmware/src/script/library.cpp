// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "script/library.h"


#include "core/store.h"

static const size_t LIMIT = 32 * 1024;  // the most that can be run

static String at(const String& file) { return "/owly/scripts/" + file; }

bool libraryLoad(const String& file, Lines& lines) {
  lines.clear();
  std::string text;
  if (!storeRead(at(file), text, LIMIT)) return false;
  lines = splitLines(text);
  return true;
}

bool librarySave(const String& file, const Lines& lines) {
  if (!storeReady()) return false;
  std::string text = joinLines(lines);
  if (text.size() > LIMIT) return false;
  disk().mkdir("/owly/scripts");
  return storeWrite(at(file), text);
}

bool libraryExists(const String& file) { return storeReady() && disk().exists(at(file)); }
bool libraryRemove(const String& file) { return storeReady() && disk().remove(at(file)); }
bool libraryRename(const String& file, const String& to) {
  if (!storeReady() || disk().exists(at(to))) return false;
  return disk().rename(at(file), at(to));
}

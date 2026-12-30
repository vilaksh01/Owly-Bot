// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/data/notes.h"


#include <algorithm>

#include "core/store.h"

static const char* const FOLDER = "/owly/notes";
static uint32_t version = 1;

static String at(const String& name) { return String(FOLDER) + "/" + name; }
static bool safe(const String& name) { return noteNameSafe(std::string(name.c_str())); }

std::vector<NoteFile> noteList() {
  std::vector<NoteFile> out;
  if (!storeReady()) return out;
  File dir = disk().open(FOLDER);
  if (!dir) return out;
  for (File f = dir.openNextFile(); f && (int)out.size() < MAX_NOTE_FILES; f = dir.openNextFile()) {
    String name = f.name();
    name = name.substring(name.lastIndexOf('/') + 1);
    if (f.isDirectory() || !safe(name)) continue;
    NoteFile n;
    n.name = name;
    n.size = f.size();
    n.at = f.getLastWrite();
    out.push_back(n);
  }
  std::sort(out.begin(), out.end(), [](const NoteFile& a, const NoteFile& b) {
    return a.at != b.at ? a.at > b.at : strcmp(a.name.c_str(), b.name.c_str()) < 0;
  });
  return out;
}

bool noteRead(const String& name, std::string& text) {
  text.clear();
  return safe(name) && storeRead(at(name), text, NOTE_LIMIT);
}

bool noteWrite(const String& name, const std::string& text) {
  if (!storeReady() || !safe(name) || text.size() > NOTE_LIMIT) return false;
  disk().mkdir(FOLDER);
  if (!storeWrite(at(name), text)) return false;
  version++;
  return true;
}

bool noteDelete(const String& name) {
  if (!storeReady() || !safe(name) || !disk().remove(at(name))) return false;
  version++;
  return true;
}

bool noteExists(const String& name) { return storeReady() && safe(name) && disk().exists(at(name)); }

String noteFreeName(const std::string& text) {
  String name = noteFileName(text).c_str(), stem = name.substring(0, name.length() - 3);
  for (int n = 2; noteExists(name) && n < 100; n++) name = stem + " " + String(n) + ".md";
  return name;
}

uint32_t notesVersion() { return version; }

uint32_t notesCardId() {
  if (!storeReady()) return 0;
  std::string text;
  const String path = at(".sync-id");
  if (storeRead(path, text, 16) && text.size()) return strtoul(text.c_str(), nullptr, 10);
  uint32_t id = esp_random() | 1;
  disk().mkdir(FOLDER);
  return storeWrite(path, std::to_string(id)) ? id : 0;
}

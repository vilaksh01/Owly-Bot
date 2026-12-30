// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/backup.h"

#include <Preferences.h>

#include "core/data/backup.h"
#include "core/music/music_log.h"
#include "core/store.h"

static const char* const PATH = "/owly/settings.owly";

static std::string read(const SavedPlace& place) {
  Preferences p;
  p.begin(place.space, true);
  std::string out;
  if (place.as == SavedAs::Text) {
    out = p.getString(place.key).c_str();
  } else if (place.as == SavedAs::Number) {
    out = (char)p.getUChar(place.key);
  } else {
    out.resize(p.getBytesLength(place.key));
    if (!out.empty()) p.getBytes(place.key, &out[0], out.size());
  }
  p.end();
  return out;
}

static bool there(const SavedPlace& place) {
  Preferences p;
  bool found = p.begin(place.space, true) && p.isKey(place.key);
  p.end();
  return found;
}

static bool write(const SavedPlace& place, const std::string& data) {
  Preferences p;
  if (!p.begin(place.space, false)) return false;
  bool done;
  if (place.as == SavedAs::Text) done = p.putString(place.key, data.c_str()) == strlen(data.c_str());
  else if (place.as == SavedAs::Number) done = p.putUChar(place.key, data[0]) == 1;
  else done = p.putBytes(place.key, data.data(), data.size()) == data.size();
  p.end();
  return done;
}

static void forget(const SavedPlace& place) {
  Preferences p;
  p.begin(place.space, false);
  p.remove(place.key);
  p.end();
}

bool backupSave() {
  musicLogSave();  // it waits for a quiet moment otherwise
  Backup backup;
  for (int i = 0; i < SAVED_PLACE_COUNT; i++)
    if (there(SAVED_PLACES[i])) backup[backupName(SAVED_PLACES[i])] = read(SAVED_PLACES[i]);
  return storeWrite(PATH, backupWrite(backup));
}

bool backupThere() { return storeReady() && disk().exists(PATH); }

time_t backupMade() {
  if (!backupThere()) return 0;
  File f = disk().open(PATH);
  return f ? f.getLastWrite() : 0;
}

bool backupRestore() {
  std::string file;
  Backup backup;
  if (!storeRead(PATH, file) || !backupRead(file, backup)) return false;
  bool whole = true;
  for (int i = 0; i < SAVED_PLACE_COUNT; i++) {
    const SavedPlace& place = SAVED_PLACES[i];
    auto found = backup.find(backupName(place));
    if (found != backup.end()) whole &= write(place, found->second);
    else if (there(place)) forget(place);  // it was not set when the backup was made
  }
  return whole;
}

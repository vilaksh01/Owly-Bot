// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <Preferences.h>

#include <memory>

#include "core/music/music_log.h"

static MusicLog log_;
MusicLog& musicLog() { return log_; }

void musicLogLoad() {
  Preferences p;
  p.begin("owlymusic", true);
  size_t bytes = p.getBytesLength("top");
  if (bytes && bytes % sizeof(TrackStat) == 0 && bytes <= sizeof(TrackStat) * MUSIC_KEPT) {
    std::unique_ptr<TrackStat[]> in(new TrackStat[MUSIC_KEPT]);  // given back: it is needed once
    p.getBytes("top", in.get(), bytes);
    log_.restore(in.get(), (int)(bytes / sizeof(TrackStat)));
  }
  p.end();
}

void musicLogSave() {
  if (!log_.changed()) return;
  Preferences p;
  p.begin("owlymusic", false);
  p.putBytes("top", log_.table(), sizeof(TrackStat) * log_.count());
  p.end();
  log_.saved();
}

void musicLogForget() {
  log_.clear();
  Preferences p;
  p.begin("owlymusic", false);
  p.remove("top");
  p.end();
  log_.saved();
}

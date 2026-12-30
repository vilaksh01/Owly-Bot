// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What you listen to most, learnt from what Owly sees playing. It stays on the device (never sent anywhere),
// can be switched off and cleared in Settings, and nothing is made up: a song counts for the seconds it really
// played. No hardware here, so it is tested on a computer.
#pragma once
#include <stdint.h>

struct TrackStat {
  char title[40] = "", artist[28] = "";
  uint16_t plays = 0;  // listened to for 30 seconds or more, once for each time it was started
  uint32_t seconds = 0;
};
struct ArtistStat {
  char name[28] = "";
  uint32_t seconds = 0;
  uint16_t plays = 0;
};

const int MUSIC_KEPT = 30;

class MusicLog {
 public:
  // `seconds` of this song have just played. Songs are told apart by title and artist, in any case.
  void heard(const char* title, const char* artist, uint32_t seconds);
  int top(TrackStat* out, int most) const;        // most listened first
  int artists(ArtistStat* out, int most) const;   // the same, by artist
  uint32_t totalSeconds() const;
  int count() const { return n_; }
  void clear();
  // For keeping it: the table as it is, and putting it back.
  const TrackStat* table() const { return t_; }
  void restore(const TrackStat* from, int n);
  bool changed() const { return changed_; }
  void saved() { changed_ = false; }

 private:
  TrackStat t_[MUSIC_KEPT];
  int n_ = 0;
  int now_ = -1;               // the song playing now
  uint32_t session_ = 0;       // seconds of it since it began
  bool counted_ = false;       // it has already been counted as a play
  bool changed_ = false;
};

MusicLog& musicLog();  // the one the device keeps (core/music/music_log_store.cpp)
void musicLogLoad();
void musicLogSave();   // when something changed
void musicLogForget();

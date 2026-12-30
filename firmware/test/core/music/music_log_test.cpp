// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/music/music_log.h"

#include <stdio.h>
#include <string.h>

#include <string>

#include <initializer_list>

#include "test/check.h"

TEST(musicTests) {
  MusicLog log;
  TrackStat top[5];
  ArtistStat artists[5];
  CHECK(log.top(top, 5) == 0 && log.totalSeconds() == 0 && log.artists(artists, 5) == 0);
  log.heard("", "Nobody", 10), log.heard(nullptr, "x", 10), log.heard("Song", "Band", 0);  // nothing to count
  CHECK(log.count() == 0);
  for (int i = 0; i < 29; i++) log.heard("Song A", "Band", 1);
  CHECK(log.top(top, 5) == 1 && top[0].plays == 0 && top[0].seconds == 29);  // not yet a play: under 30 s
  log.heard("  song a ", "BAND", 1);                                             // the same song, in any case
  CHECK(log.count() == 1 && log.top(top, 5) == 1 && top[0].plays == 1 && top[0].seconds == 30);
  log.heard("Song A", "Band", 60);  // still the same listening: not another play
  CHECK(log.top(top, 5) == 1 && top[0].plays == 1 && top[0].seconds == 90);
  log.heard("Song B", "Band", 40);
  log.heard("Song A", "Band", 40);  // back to A: that is a new start, so another play
  CHECK(log.top(top, 5) == 2 && std::string(top[0].title) == "Song A" && top[0].plays == 2 && top[0].seconds == 130);
  CHECK(std::string(top[1].title) == "Song B" && top[1].plays == 1);
  log.heard("Solo", "Other", 200);
  CHECK(log.top(top, 2) == 2 && std::string(top[0].title) == "Solo" && std::string(top[1].title) == "Song A");
  CHECK(log.artists(artists, 5) == 2 && std::string(artists[0].name) == "Other" && artists[0].seconds == 200 && std::string(artists[1].name) == "Band" && artists[1].seconds == 130 + 40 && artists[1].plays == 3);
  CHECK(log.totalSeconds() == 130 + 40 + 200);
  log.heard("No artist", "", 5);
  CHECK(log.artists(artists, 5) == 2);  // a song with no artist is not anybody's
  // the table is full: the song listened to least makes room
  MusicLog many;
  char name[16];
  for (int i = 0; i < MUSIC_KEPT + 5; i++) {
    snprintf(name, sizeof(name), "Song %d", i);
    many.heard(name, "X", 10 + i);
  }
  CHECK(many.count() == MUSIC_KEPT);
  CHECK(many.top(top, 1) == 1 && std::string(top[0].title) == "Song 34");
  // putting it back
  MusicLog again;
  again.restore(log.table(), log.count());
  CHECK(again.count() == log.count() && !again.changed() && again.totalSeconds() == log.totalSeconds());
  again.clear();
  CHECK(again.count() == 0 && again.top(top, 5) == 0);
  // a long title is cut on a letter, never in half
  MusicLog cut;
  std::string long_(60, 'a');
  cut.heard(long_.c_str(), "A", 1);
  CHECK(cut.top(top, 1) == 1 && strlen(top[0].title) == sizeof(top[0].title) - 1);
  std::string wide = std::string(38, 'a') + "\xE6\x97\xA5\xE6\x9C\xAC";  // 38 bytes then two 3-byte letters
  cut.heard(wide.c_str(), "A", 1);
  CHECK(cut.count() == 2);
  for (const TrackStat* t = cut.table(); t < cut.table() + cut.count(); t++) CHECK(strlen(t->title) <= 39);
}

TEST(songsHeardAlikeAreOrderedByPlays) {
  MusicLog log;
  TrackStat top[2];
  log.heard("Often", "A", 30), log.heard("Once", "A", 60), log.heard("Often", "A", 30);
  CHECK(log.top(top, 2) == 2 && top[0].seconds == top[1].seconds && !strcmp(top[0].title, "Often") && top[0].plays == 2);
}

TEST(damagedSongsFromStorageAreMadeSafe) {
  TrackStat saved[2];
  for (TrackStat& song : saved) {  // no text has an end
    memset(song.title, 'x', sizeof song.title);
    memset(song.artist, 'x', sizeof song.artist);
  }
  MusicLog log;
  log.restore(saved, 2);
  TrackStat top[2];
  CHECK(log.top(top, 2) == 2);
  CHECK(strlen(top[0].title) == sizeof(top[0].title) - 1 && strlen(top[0].artist) == sizeof(top[0].artist) - 1);
  log.restore(saved, -1);
  CHECK(log.count() == 0);
}

TEST(aLongTitleKeepsWholeLetters) {
  MusicLog log;
  TrackStat top[1];
  const size_t room = sizeof(top[0].title) - 1;
  for (size_t letters : {room - 2, room - 1, room}) {  // then one of two bytes: it fits, it does not, there is no room
    log.clear();
    std::string start(letters, 'a');
    log.heard((start + "\xc3\xa9").c_str(), "A", 5);
    CHECK(log.top(top, 1) == 1 && std::string(top[0].title) == (letters == room - 2 ? start + "\xc3\xa9" : start));
  }
}

TEST(artistsAreOrderedByTime) {
  MusicLog log;
  log.heard("1", "Short", 10), log.heard("2", "Long", 40), log.heard("3", "SHORT", 20), log.heard("4", "", 99);
  ArtistStat all[3];
  CHECK(log.artists(all, 3) == 2 && !strcmp(all[0].name, "Long") && !strcmp(all[1].name, "Short") && all[1].seconds == 30);
}

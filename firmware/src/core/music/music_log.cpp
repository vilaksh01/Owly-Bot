// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/music/music_log.h"

#include <ctype.h>
#include <string.h>

#include <algorithm>
#include <string>

static std::string key(const char* s) {
  std::string out;
  bool space = false;
  for (; *s; s++) {
    unsigned char c = (unsigned char)*s;
    if (c <= ' ') {
      space = !out.empty();
      continue;
    }
    if (space) out += ' ', space = false;
    out += (char)(c < 0x80 ? tolower(c) : c);
  }
  return out;
}

static void copy(char* to, size_t size, const char* from) {
  std::string t = from;
  size_t a = t.find_first_not_of(" \t\r\n"), b = t.find_last_not_of(" \t\r\n");
  t = a == std::string::npos ? std::string() : t.substr(a, b - a + 1);
  if (t.size() >= size) {  // never cut a letter in half
    size_t cut = size - 1;
    while (cut && ((unsigned char)t[cut] & 0xC0) == 0x80) cut--;
    t.resize(cut);
  }
  strncpy(to, t.c_str(), size - 1);
  to[size - 1] = 0;
}

void MusicLog::heard(const char* title, const char* artist, uint32_t seconds) {
  if (!title || !*title || !seconds) return;
  std::string want = key(title) + '\x1f' + key(artist ? artist : "");
  int at = -1;
  for (int i = 0; i < n_ && at < 0; i++)
    if (key(t_[i].title) + '\x1f' + key(t_[i].artist) == want) at = i;
  if (at < 0) {
    if (n_ == MUSIC_KEPT) {  // room for it: the song listened to least goes
      int least = 0;
      for (int i = 1; i < n_; i++)
        if (t_[i].seconds < t_[least].seconds) least = i;
      for (int i = least; i + 1 < n_; i++) t_[i] = t_[i + 1];
      n_--;
      if (now_ > least) now_--;
      else if (now_ == least) now_ = -1;
    }
    at = n_++;
    t_[at] = TrackStat();
    copy(t_[at].title, sizeof(t_[at].title), title);
    copy(t_[at].artist, sizeof(t_[at].artist), artist ? artist : "");
  }
  if (at != now_) now_ = at, session_ = 0, counted_ = false;  // a different song began
  t_[at].seconds += seconds;
  session_ += seconds;
  if (session_ >= 30 && !counted_) t_[at].plays++, counted_ = true;
  changed_ = true;
}

int MusicLog::top(TrackStat* out, int most) const {
  int order[MUSIC_KEPT];
  for (int i = 0; i < n_; i++) order[i] = i;
  std::stable_sort(order, order + n_, [&](int a, int b) {
    if (t_[a].seconds != t_[b].seconds) return t_[a].seconds > t_[b].seconds;
    return t_[a].plays > t_[b].plays;
  });
  int give = std::min(n_, most);
  for (int i = 0; i < give; i++) out[i] = t_[order[i]];
  return give;
}

int MusicLog::artists(ArtistStat* out, int most) const {
  ArtistStat all[MUSIC_KEPT];
  int n = 0;
  for (int i = 0; i < n_; i++) {
    if (!t_[i].artist[0]) continue;  // a song with no artist is not anybody's
    int at = -1;
    for (int k = 0; k < n && at < 0; k++)
      if (key(all[k].name) == key(t_[i].artist)) at = k;
    if (at < 0) {
      at = n++;
      all[at] = ArtistStat();
      copy(all[at].name, sizeof(all[at].name), t_[i].artist);
    }
    all[at].seconds += t_[i].seconds;
    all[at].plays += t_[i].plays;
  }
  std::stable_sort(all, all + n, [](const ArtistStat& a, const ArtistStat& b) { return a.seconds > b.seconds; });
  int give = std::min(n, most);
  for (int i = 0; i < give; i++) out[i] = all[i];
  return give;
}

uint32_t MusicLog::totalSeconds() const {
  uint32_t sum = 0;
  for (int i = 0; i < n_; i++) sum += t_[i].seconds;
  return sum;
}

void MusicLog::clear() {
  n_ = 0, now_ = -1, session_ = 0, counted_ = false;
  changed_ = true;
}

void MusicLog::restore(const TrackStat* from, int n) {
  n_ = std::min(std::max(n, 0), MUSIC_KEPT);
  for (int i = 0; i < n_; i++) {
    t_[i] = from[i];
    t_[i].title[sizeof(t_[i].title) - 1] = 0, t_[i].artist[sizeof(t_[i].artist) - 1] = 0;
  }
  now_ = -1, session_ = 0, counted_ = false, changed_ = false;
}

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/media.h"

#include "core/state.h"

NowPlaying np, npPhone;

void mediaPublish(const NowPlaying& from, bool started) {
  if (mediaPlaying() && np.conn != from.conn && !started) return;
  bool stopped = np.conn == from.conn && !from.playing;
  np = from;
  if (stopped && npPhone.playing && npPhone.title.length() && npPhone.conn != from.conn) np = npPhone;
  if (started) mediaStarted();
  st.dirty = true;
}

bool mediaKnown() { return np.title.length() && (np.playing || millis() - np.changedMs < 10 * 60000); }
bool mediaPlaying() { return np.playing && np.title.length(); }

float mediaElapsed() {
  float t = np.elapsed;
  if (np.playing) t += (millis() - np.atMs) / 1000.0f * np.rate;
  return np.duration > 0 ? min(t, np.duration) : t;
}

void mediaStarted() {
  for (auto& d : st.devices)
    if (d.used && d.conn == np.conn) st.target = np.conn;
}

String mediaSource() {
  for (auto& d : st.devices)
    if (d.used && d.conn == np.conn) return d.name;
  return "";
}

void mediaForget(uint16_t conn) {
  if (npPhone.conn == conn) npPhone = NowPlaying();
  if (np.conn != conn) return;
  np = npPhone;
  st.dirty = true;
}

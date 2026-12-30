// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/listening.h"

#include <Arduino.h>

#include "core/music/media.h"
#include "core/music/music_log.h"
#include "core/settings.h"

void listeningPoll() {
  static uint32_t last = 0, kept = 0;
  uint32_t now = millis();
  if (now - last < 1000) return;
  uint32_t seconds = min<uint32_t>(3, (now - last + 500) / 1000);  // a stalled loop does not invent minutes
  last = now;
  if (cfg.musicLog && mediaKnown() && mediaPlaying() && !np.pretend && np.title.length())
    musicLog().heard(np.title.c_str(), np.artist.c_str(), seconds);
  if (now - kept > 300000) {  // spare the flash: every five minutes, and only if something changed
    kept = now;
    musicLogSave();
  }
}

// SPDX-License-Identifier: Apache-2.0
// How the owl feels, and why, and the hours it has learned you keep. No hardware here, so it
// can be tested on a computer.
#pragma once
#include <stdint.h>

enum Mood : uint8_t {
  OWL_AWAKE, OWL_WINK_LEFT, OWL_HAPPY, OWL_BLINK_TWICE, OWL_SURPRISED, OWL_WINK_RIGHT, OWL_ASLEEP,
  OWL_ANGRY, OWL_SAD, OWL_FOCUSED, OWL_SIDE_EYE, OWL_DIZZY, OWL_LOVE, OWL_YAWN, OWL_CURIOUS,
  OWL_LOOKING, OWL_PLAYFUL, OWL_GRUMPY, OWL_HOT, OWL_MOODS
};
uint32_t owlMoodMs(Mood mood);  // how long one lasts

// ---- your daily rhythm: which hours you are usually around ----
struct Rhythm {
  uint32_t day = 0;   // the last day it was used on, as days since 1970
  uint32_t seen = 0;  // a bit for each hour already counted that day
  uint16_t days = 0;  // how many days it has been learning
  uint8_t hour[24] = {};
};

// Records a use at this hour of this day. True when something changed and is worth saving.
inline bool rhythmUse(Rhythm& r, uint32_t day, int hour) {
  if (hour < 0 || hour > 23) return false;
  if (day != r.day) {
    uint32_t gone = r.day && day > r.day ? day - r.day : 0;
    for (uint32_t i = 0; i < gone && i < 30; i++)  // old habits fade
      for (auto& h : r.hour) h = h * 7 / 8;
    r.day = day;
    r.seen = 0;
    if (r.days < 999) r.days++;
  }
  if (r.seen >> hour & 1) return false;
  r.seen |= 1u << hour;
  r.hour[hour] += (255 - r.hour[hour]) / 4;
  return true;
}
// Neither is claimed until there are a few days to go on.
inline bool rhythmUsual(const Rhythm& r, int hour) { return r.days >= 3 && r.hour[hour % 24] >= 90; }
inline bool rhythmQuiet(const Rhythm& r, int hour) { return r.days >= 5 && r.hour[hour % 24] < 24; }

// ---- the body: what the motion sensor says ----
enum class Moved : uint8_t { No, Lifted, Shaken };
struct Motion {
  float x = 0, y = 0, z = 1;  // which way is down, smoothed (in g)
  uint32_t movedAt = 0;
  bool started = false;
};
Moved motionFeed(Motion& m, float ax, float ay, float az, uint32_t ms);
inline bool faceDown(const Motion& m) { return m.z < -0.8f; }

// ---- the mind ----
struct Around {
  bool waiting, working;  // your agents
  bool lowBattery, hot, faceDown;
  bool lateNight, quietHour, usualHour;  // the clock, and what it has learned about you
  int unread;
  uint32_t untouchedMs;  // since you last touched or moved it
};
struct Mind {
  uint8_t turn = 0, disturbed = 0;
  uint32_t disturbedAt = 0, shakenAt = 0;
};
Mood owlNext(Mind& mind, const Around& around);  // what to do after a calm moment
Mood owlMoved(Mind& mind, Moved moved, Mood now, bool lateNight, uint32_t ms);

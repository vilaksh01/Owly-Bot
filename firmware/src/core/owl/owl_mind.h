// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// How the owl feels, and why, and the hours it has learned you keep. No hardware here, so it
// can be tested on a computer.
#pragma once
#include <stdint.h>

enum Mood : uint8_t {
  OWL_AWAKE, OWL_WINK_LEFT, OWL_HAPPY, OWL_BLINK_TWICE, OWL_SURPRISED, OWL_WINK_RIGHT, OWL_ASLEEP,
  OWL_ANGRY, OWL_SAD, OWL_FOCUSED, OWL_SIDE_EYE, OWL_DIZZY, OWL_LOVE, OWL_YAWN, OWL_CURIOUS,
  OWL_LOOKING, OWL_PLAYFUL, OWL_GRUMPY, OWL_HOT,
  OWL_GROOVE,    // music is playing
  OWL_CHARGING,  // just plugged in
  OWL_LOW,       // the battery is running out
  OWL_FULL,      // the battery is full
  OWL_MOODS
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
// How many whole days since it was last used, when it is used on `day`: 0 on the same day or the first time.
inline int rhythmAway(const Rhythm& r, uint32_t day) { return r.day && day > r.day ? (int)(day - r.day) : 0; }
// Neither is claimed until there are a few days to go on.
inline bool rhythmUsual(const Rhythm& r, int hour) { return r.days >= 3 && r.hour[hour % 24] >= 90; }
inline bool rhythmQuiet(const Rhythm& r, int hour) { return r.days >= 5 && r.hour[hour % 24] < 24; }

// ---- sleep: when the owl goes to bed, and for how long (the two choices on Settings) ----
inline int owlBedHour(int choice) {
  static const int hour[5] = {21, 22, 23, 0, 1};
  return hour[choice >= 0 && choice < 5 ? choice : 2];
}
inline int owlSleepHours(int choice) { return 5 + (choice >= 0 && choice < 6 ? choice : 2); }
inline bool owlAsleepAt(int hour, int bedChoice, int hoursChoice) {
  return hour >= 0 && hour < 24 && (hour - owlBedHour(bedChoice) + 24) % 24 < owlSleepHours(hoursChoice);
}

// ---- the heat: when the board is warm enough for the owl to look hot ----
const float OWL_HOT_AT = 62;  // degrees at the power chip. Warm from charging is about 45
// Hot above 62 degrees, and until it has cooled to 58. A reading below 0 (the chip cannot say) or of 120 or more is not
// believed.
inline bool owlHot(bool was, float degrees) {
  return degrees >= 0 && degrees < 120 && degrees > (was ? OWL_HOT_AT - 4 : OWL_HOT_AT);
}

// ---- the body: what the motion sensor says ----
enum class Moved : uint8_t { No, Lifted, Shaken };
struct Motion {
  float x = 0, y = 0, z = 1;  // which way is down, smoothed (in g)
  uint32_t movedAt = 0;
  bool started = false;
};
Moved motionFeed(Motion& m, float ax, float ay, float az, uint32_t ms);
inline bool faceDown(const Motion& m) { return m.z < -0.8f; }

// How it is being kept, from the way gravity pulls on it (+x is right, +y the top of the screen,
// +z out of the glass). Held: in a hand, or propped at some other angle.
enum class Posture : uint8_t { Flat, FaceDown, Upright, UpsideDown, OnSide, Held };
Posture postureOf(const Motion& m);
const char* postureName(Posture p);

// ---- the mind ----
struct Around {
  bool waiting, working;  // your agents
  bool lowBattery, hot, faceDown;
  bool music;            // something is playing
  bool lively;           // and it is loud and full: the microphone hears it
  Posture posture;       // lying flat, upright, hanging upside down...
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
Mood owlPlaced(Posture before, Posture now);  // how it takes being put down another way up; OWL_AWAKE: no remark

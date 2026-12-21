// SPDX-License-Identifier: Apache-2.0
#include "services/owl.h"

#include <M5Unified.h>
#include <Preferences.h>
#include <time.h>

#include "core/owl_mind.h"
#include "core/state.h"
#include "hal/fx.h"
#include "hal/power.h"

static const float HOT_AT = 62;  // degrees at the power chip: warm on charge is about 45

static Motion body;
static Mind mind;
static Rhythm rhythm;
static bool loaded = false;
static Mood mood = OWL_AWAKE;
static uint32_t moodAt = 0, moodUntil = 4000, touchedAt = 0;
static bool hot = false;

static bool clockNow(struct tm& t, uint32_t& day) {
  if (!st.clockSet) return false;
  time_t now = time(nullptr);
  localtime_r(&now, &t);
  day = now / 86400;
  return true;
}

static void load() {
  if (loaded) return;
  loaded = true;
  Preferences p;
  p.begin("owlypet", true);
  if (p.getBytesLength("rhythm") == sizeof(rhythm)) p.getBytes("rhythm", &rhythm, sizeof(rhythm));
  p.end();
}

void owlTouched() {
  touchedAt = millis();
  static uint32_t lookedAt = 0;
  if (lookedAt && touchedAt - lookedAt < 60000) return;  // once a minute is enough to learn from
  lookedAt = touchedAt | 1;
  struct tm t;
  uint32_t day;
  if (!clockNow(t, day)) return;
  load();
  if (!rhythmUse(rhythm, day, t.tm_hour)) return;  // at most once an hour, to spare the flash
  Preferences p;
  p.begin("owlypet", false);
  p.putBytes("rhythm", &rhythm, sizeof(rhythm));
  p.end();
}

static void become(Mood next, uint32_t now, uint32_t ms) {
  mood = next;
  st.mood = next;
  moodAt = now;
  moodUntil = now + (ms ? ms : owlMoodMs(next) + (next == OWL_AWAKE ? random(1500) : 0));
}

static bool late() {
  struct tm t;
  uint32_t day;
  return clockNow(t, day) && (t.tm_hour >= 23 || t.tm_hour < 6);
}

static Around around(uint32_t now) {
  Around a = {};
  int waiting = st.ask.active;
  for (auto& s : st.sessions) {
    waiting += s.used && s.state == "waiting";
    a.working |= s.used && s.state == "running";
  }
  a.waiting = waiting > 0;
  a.lowBattery = !cableIn() && batteryPercent() <= 20;
  a.hot = hot;
  a.faceDown = faceDown(body);
  a.lateNight = late();
  struct tm t;
  uint32_t day;
  if (clockNow(t, day)) a.usualHour = rhythmUsual(rhythm, t.tm_hour), a.quietHour = rhythmQuiet(rhythm, t.tm_hour);
  a.unread = st.unread;
  uint32_t still = now - body.movedAt, idle = now - touchedAt;
  a.untouchedMs = still < idle ? still : idle;
  return a;
}

// Things that happen are answered at once, rather than at the next quiet moment.
static void notice(uint32_t now) {
  static int wasWaiting = 0, wasRunning = 0;
  static bool wasIn = true, wasHot = false;
  int waiting = st.ask.active, running = 0;
  for (auto& s : st.sessions) {
    waiting += s.used && s.state == "waiting";
    running += s.used && s.state == "running";
  }
  bool in = cableIn();
  if (waiting > wasWaiting) become(OWL_SURPRISED, now, 0);
  else if (running < wasRunning && waiting == wasWaiting) become(OWL_LOVE, now, 0);  // one finished
  else if (in && !wasIn) become(OWL_HAPPY, now, 0);
  else if (hot && !wasHot) become(OWL_HOT, now, 0);
  wasWaiting = waiting, wasRunning = running, wasIn = in, wasHot = hot;
}

// What it says when you do something to it. Looking about and dozing are silent.
static void speak(Mood next) {
  OwlCall call;
  switch (next) {
    case OWL_PLAYFUL: call = OwlCall::Playful; break;
    case OWL_GRUMPY: call = OwlCall::Grumpy; break;
    case OWL_DIZZY: call = OwlCall::Dizzy; break;
    case OWL_ANGRY: call = OwlCall::Angry; break;
    case OWL_CURIOUS: call = OwlCall::Curious; break;
    default: return;
  }
  fxCall(call, late());  // you asked for it, so it answers: more quietly at night
}

void owlFeel(Moved moved) {
  uint32_t now = millis();
  Mood next = owlMoved(mind, moved, mood, late(), now);
  if (next == mood) return;
  become(next, now, 0);
  static uint32_t chirpedAt = 0;
  if (next == OWL_CURIOUS) {
    if (chirpedAt && now - chirpedAt < 600000) return;  // picked up often: no chirp every time
    chirpedAt = now | 1;
  }
  speak(next);
}

void owlPoll() {
  uint32_t now = millis();
  static uint32_t sensedAt = 0, warmedAt = 0, fingerAt = 0, liftedAt = 0;
  if (M5.Touch.getCount()) fingerAt = now, liftedAt = 0;  // a press jolts it, but is not a lift
  if (now - sensedAt < 50) return;
  sensedAt = now;
  load();
  float ax, ay, az;
  static uint32_t buzzedAt = 0;
  if (fxBuzzing()) buzzedAt = now;
  M5.Imu.update();
  if (M5.Imu.getAccel(&ax, &ay, &az)) {
    Moved moved = motionFeed(body, ax, ay, az, now);
    if (now - buzzedAt > 600) {  // not its own buzzing
      if (moved == Moved::Shaken) owlFeel(moved);
      if (moved == Moved::Lifted) liftedAt = now | 1;
    }
  }
  // wait a moment: the jolt of a press can be felt before the finger is
  if (liftedAt && now - liftedAt >= 300) {
    if (!fingerAt || now - fingerAt > 1500) owlFeel(Moved::Lifted);
    liftedAt = 0;
  }
  if (now - warmedAt > 5000) {
    warmedAt = now;
    float heat = M5.Power.Axp192.getInternalTemperature();
    hot = heat > (hot ? HOT_AT - 4 : HOT_AT) && heat < 120;
  }
  notice(now);
  if ((int32_t)(now - moodUntil) < 0) return;
  if (mood == OWL_AWAKE) {
    become(owlNext(mind, around(now)), now, 0);
  } else if (mood == OWL_ASLEEP) {
    if (owlNext(mind, around(now)) == OWL_ASLEEP) moodUntil = now + owlMoodMs(OWL_ASLEEP);  // sleeps on
    else become(OWL_BLINK_TWICE, now, 0);
  } else {
    become(OWL_AWAKE, now, 0);
  }
}

Mood owlMood() { return mood; }
uint32_t owlMoodAt() { return moodAt; }
void owlForce(Mood next, uint32_t ms) {
  if (next < OWL_MOODS) become(next, millis(), ms);
}
void owlTilt(float& x, float& y) {
  x = constrain(-body.x * 2.2f, -1.0f, 1.0f);
  y = constrain((body.z - 0.6f) * 1.2f, -1.0f, 1.0f);
}

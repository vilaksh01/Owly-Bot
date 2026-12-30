// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/owl.h"

#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

#include "hal/input.h"
#include "core/owl/owl_mind.h"
#include "core/state.h"
#include "core/look/theme.h"
#include "hal/beat.h"
#include "hal/board.h"
#include "hal/fx.h"
#include "core/lang.h"
#include "core/music/media.h"
#include "core/settings.h"
#include "hal/power.h"


static Motion body;
static float swing = 0;  // how far a push sideways has moved the eyes, fading back to nothing
static Mind mind;
static Rhythm rhythm;
static bool loaded = false;
static Mood mood = OWL_AWAKE;
static uint32_t moodAt = 0, moodUntil = 4000, touchedAt = 0;
static bool hot = false;

static void become(Mood next, uint32_t now, uint32_t ms);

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
  // The first touch after a day or more: it has been waiting for you.
  int away = rhythmAway(rhythm, day);
  if (away >= 2 || (away == 1 && t.tm_hour >= 5 && t.tm_hour < 11)) {
    Mood greeting = away >= 2 ? OWL_LOVE : OWL_HAPPY;
    become(greeting, touchedAt, 0);
    fxReact(greeting);
    toast(petName(), tr(away >= 2 ? "Missed you" : "Good morning", cfg.lang), SIGNAL);
  }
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
  return clockNow(t, day) && owlAsleepAt(t.tm_hour, cfg.bedtime, cfg.owlSleep);
}

static Posture posture = Posture::Flat;

// Only a posture that has lasted a moment counts, so that a hand turning it over is not remarked on.
static void notePosture(uint32_t now) {
  static Posture seen = Posture::Flat;
  static uint32_t since = 0;
  Posture nowIs = postureOf(body);
  if (nowIs != seen) seen = nowIs, since = now | 1;
  if (!since || now - since < 1200 || seen == posture) return;
  Posture before = posture;
  posture = seen;
  Mood remark = owlPlaced(before, posture);
  if (remark != OWL_AWAKE && mood == OWL_AWAKE) become(remark, now, 0);
}

static Around around(uint32_t now) {
  Around a = {};
  int waiting = st.ask.active;
  for (auto& s : st.sessions) {
    waiting += s.used && s.state == "waiting";
    a.working |= s.used && s.state == "running";
  }
  for (auto& c : st.pcs) a.working |= c.hard && computerKnown(c, now);  // it works along with your computer
  a.waiting = waiting > 0;
  a.lowBattery = !cableIn() && batteryPercent() <= 20;
  a.hot = hot;
  a.music = cfg.vibes && mediaPlaying();
  float bass, treble, loud;
  beatBands(bass, treble, loud);
  a.lively = a.music && loud > 0.75f && bass > 0.45f;  // a full, strong sound
  a.faceDown = faceDown(body);
  a.posture = posture;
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
// Each battery remark is made once: the next one waits until the battery has gone well the other way.
static Mood batteryNews(bool in, int percent, bool mayTell) {
  static bool tellFull = true, tellLow = true, tellVeryLow = true;
  if (percent < 90 || !in) tellFull = true;
  if (percent > 30 || in) tellLow = tellVeryLow = true;
  if (!mayTell) return OWL_AWAKE;
  if (in && percent >= 100 && tellFull) return tellFull = false, OWL_FULL;
  if (!in && percent <= 10 && tellVeryLow) return tellVeryLow = tellLow = false, OWL_LOW;
  if (!in && percent <= 20 && tellLow) return tellLow = false, OWL_LOW;
  return OWL_AWAKE;
}

static void notice(uint32_t now) {
  static int wasWaiting = 0, wasRunning = 0;
  static bool wasIn = true, wasHot = false, wasMusic = false;
  static uint32_t lastNote = 0;
  static int wasNotes = -1;
  int waiting = st.ask.active, running = 0;
  for (auto& s : st.sessions) {
    waiting += s.used && s.state == "waiting";
    running += s.used && s.state == "running";
  }
  bool in = cableIn(), music = cfg.vibes && mediaPlaying();
  // Every message that arrives, from any app, makes the owl look: the toast and lights may be quiet, it is not.
  uint32_t newest = st.noteCount ? st.notes[0].uid : 0;
  bool fresh = wasNotes >= 0 && newest && newest != lastNote && st.noteCount >= wasNotes;
  lastNote = newest, wasNotes = st.noteCount;
  Mood heard = OWL_AWAKE;
  if (waiting > wasWaiting) heard = OWL_SURPRISED;
  else if (fresh) heard = OWL_LOOKING;
  else if (running < wasRunning && waiting == wasWaiting) heard = OWL_LOVE;  // one finished
  else if (in && !wasIn) heard = OWL_CHARGING;
  else if (hot && !wasHot) heard = OWL_HOT;
  Mood battery = batteryNews(in, batteryPercent(), heard == OWL_AWAKE);
  if (battery != OWL_AWAKE) heard = battery;
  if (heard == OWL_AWAKE && music && !wasMusic && mood != OWL_ASLEEP) heard = OWL_GROOVE;
  if (heard != OWL_AWAKE) become(heard, now, 0);
  if (heard != OWL_AWAKE && heard != OWL_LOOKING) fxReact(heard);  // a message has lights and a buzz of its own
  wasWaiting = waiting, wasRunning = running, wasIn = in, wasHot = hot, wasMusic = music;
}

void owlRelieved() {
  if (mood == OWL_AWAKE || mood == OWL_FOCUSED) become(OWL_HAPPY, millis(), 0);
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
  if (input::fingers()) fingerAt = now, liftedAt = 0;  // a press jolts it, but is not a lift
  if (now - sensedAt < 50) return;
  sensedAt = now;
  load();
  float ax, ay, az;
  static uint32_t buzzedAt = 0;
  if (fxBuzzing()) buzzedAt = now;
  if (input::tilt(ax, ay, az)) {
    Moved moved = motionFeed(body, ax, ay, az, now);
    // Push the device sideways and the eyes lag behind, then swing back: they follow the movement.
    swing = constrain(swing * 0.82f - (ax - body.x) * 2.4f, -0.9f, 0.9f);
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
    hot = owlHot(hot, board::chipTemperature());
  }
  notice(now);
  notePosture(now);
  fxFeel(mood);
  if ((int32_t)(now - moodUntil) < 0) return;
  if (mood == OWL_AWAKE) {
    become(owlNext(mind, around(now)), now, 0);
  } else if (mood == OWL_ASLEEP) {
    if (owlNext(mind, around(now)) == OWL_ASLEEP) moodUntil = now + owlMoodMs(OWL_ASLEEP);  // sleeps on
    else become(OWL_BLINK_TWICE, now, 0);
  } else if (mood == OWL_GROOVE && cfg.vibes && mediaPlaying()) {
    moodUntil = now + owlMoodMs(OWL_GROOVE);  // it keeps listening for as long as the music plays
  } else {
    become(OWL_AWAKE, now, 0);
  }
}

Mood owlMood() { return mood; }
int owlDays() { load(); return rhythm.days; }
const char* owlPosture() { return postureName(posture); }
uint32_t owlMoodAt() { return moodAt; }
void owlForce(Mood next, uint32_t ms) {
  if ((unsigned)next < (unsigned)OWL_MOODS) become(next, millis(), ms);
}
void owlTilt(float& x, float& y) {
  x = constrain(-body.x * 2.2f + swing, -1.0f, 1.0f);
  y = constrain((body.z - 0.6f) * 1.2f, -1.0f, 1.0f);
}

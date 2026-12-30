// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/owl/owl_mind.h"

#include <initializer_list>

#include "test/check.h"

TEST(rhythm) {
  Rhythm r;
  CHECK(!rhythmUsual(r, 9) && !rhythmQuiet(r, 3));  // it claims nothing before it knows you
  for (uint32_t day = 100; day < 106; day++) {
    CHECK(rhythmUse(r, day, 9));
    CHECK(!rhythmUse(r, day, 9));  // once an hour: nothing new to save
  }
  CHECK(rhythmUsual(r, 9));
  CHECK(rhythmQuiet(r, 3));
  CHECK(!rhythmUse(r, 106, 24));
  rhythmUse(r, 140, 20);  // five weeks away: the old habit has faded
  CHECK(!rhythmUsual(r, 9));
}

TEST(owlMoods) {
  Motion m;
  CHECK(motionFeed(m, 0, 0, 1, 0) == Moved::No);
  CHECK(motionFeed(m, 0, 0, 1, 3000) == Moved::No);
  CHECK(motionFeed(m, 0.4f, 0, 0.9f, 3100) == Moved::Lifted);  // moved after lying still
  CHECK(motionFeed(m, -0.4f, 0, 0.9f, 3200) == Moved::No);     // and is now in the hand
  CHECK(motionFeed(m, 2.0f, 1.0f, 1.0f, 3300) == Moved::Shaken);

  Mind mind;
  CHECK(owlMoved(mind, Moved::Shaken, OWL_AWAKE, false, 100000) == OWL_DIZZY);
  CHECK(owlMoved(mind, Moved::Shaken, OWL_DIZZY, false, 100500) == OWL_DIZZY);  // the same shake
  CHECK(owlMoved(mind, Moved::Shaken, OWL_AWAKE, false, 105000) == OWL_ANGRY);  // again!
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 200000) == OWL_PLAYFUL);
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 260000) == OWL_GRUMPY);
  CHECK(owlMoved(mind, Moved::Lifted, OWL_GROOVE, false, 300000) == OWL_PLAYFUL);  // lifted while listening to music
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, false, 2000000) == OWL_PLAYFUL);  // forgiven
  CHECK(owlMoved(mind, Moved::Lifted, OWL_ASLEEP, true, 4000000) == OWL_GRUMPY);    // at night
  CHECK(owlMoved(mind, Moved::Lifted, OWL_AWAKE, false, 4100000) == OWL_CURIOUS);

  Motion pose;
  auto kept = [&](float x, float y, float z) { pose.x = x, pose.y = y, pose.z = z; return postureOf(pose); };
  CHECK(kept(0, 0, 1) == Posture::Flat);
  CHECK(kept(0, 0, -1) == Posture::FaceDown);
  CHECK(kept(0, 1, 0) == Posture::Upright);
  CHECK(kept(0, 0.85f, 0.5f) == Posture::Upright);        // propped on a stand
  CHECK(kept(0, -1, 0) == Posture::UpsideDown);           // hanging on a branch
  CHECK(kept(-1, 0, 0) == Posture::OnSide && kept(1, 0.1f, 0) == Posture::OnSide);
  CHECK(kept(0.3f, 0.4f, 0.6f) == Posture::Held);
  CHECK(owlPlaced(Posture::Upright, Posture::UpsideDown) == OWL_DIZZY);
  CHECK(owlPlaced(Posture::Upright, Posture::Flat) == OWL_YAWN);
  CHECK(owlPlaced(Posture::Held, Posture::Upright) == OWL_AWAKE);  // carried about: no remark
  CHECK(owlPlaced(Posture::Flat, Posture::Flat) == OWL_AWAKE);

  Around a = {};
  a.faceDown = true;
  CHECK(owlNext(mind, a) == OWL_ASLEEP);
  a.hot = true;
  CHECK(owlNext(mind, a) == OWL_HOT);
  a = Around();
  for (int i = 0; i < 40; i++) {  // unprovoked, it is never cross or sad
    Mood next = owlNext(mind, a);
    CHECK(next != OWL_ANGRY && next != OWL_SAD && next != OWL_GRUMPY && next < OWL_MOODS);
  }
}

TEST(awayDays) {
  Rhythm r;
  CHECK(rhythmAway(r, 20000) == 0);  // the first time ever: nothing to miss
  rhythmUse(r, 20000, 9);
  CHECK(rhythmAway(r, 20000) == 0 && rhythmAway(r, 20001) == 1 && rhythmAway(r, 20005) == 5);
  CHECK(rhythmAway(r, 19990) == 0);  // a clock that went backwards
}

TEST(moodsOfTheBody) {
  Mind mind;
  Around a = {};
  a.music = true;
  CHECK(owlNext(mind, a) == OWL_GROOVE);  // it listens to the music
  a.lively = true;
  bool danced = false, listened = false;
  for (int i = 0; i < 6; i++) {  // loud music: it dances now and then, and listens in between
    Mood m = owlNext(mind, a);
    danced |= m == OWL_PLAYFUL, listened |= m == OWL_GROOVE;
  }
  CHECK(danced && listened);
  a.lively = false;
  a.lateNight = true;
  CHECK(owlNext(mind, a) != OWL_GROOVE);  // not at night, when it is meant to be asleep
  CHECK(owlAsleepAt(23, 2, 2) && owlAsleepAt(0, 2, 2) && owlAsleepAt(5, 2, 2));  // the default: 11 PM for 7 hours
  CHECK(!owlAsleepAt(22, 2, 2) && !owlAsleepAt(6, 2, 2) && !owlAsleepAt(12, 2, 2));
  CHECK(owlAsleepAt(21, 0, 5) && owlAsleepAt(6, 0, 5) && !owlAsleepAt(7, 0, 5));  // 9 PM for 10 hours
  CHECK(!owlAsleepAt(0, 4, 0) && owlAsleepAt(1, 4, 0) && owlAsleepAt(5, 4, 0) && !owlAsleepAt(6, 4, 0));  // 1 AM for 5
  CHECK(owlAsleepAt(23, 99, 99) && !owlAsleepAt(-1, 2, 2) && !owlAsleepAt(24, 2, 2));  // a bad saved value is the default
  a = Around();
  a.music = a.waiting = true;
  Mood m = owlNext(mind, a);
  CHECK(m == OWL_CURIOUS || m == OWL_SURPRISED);  // an agent that needs you comes first
  for (int i = 0; i < OWL_MOODS; i++) CHECK(owlMoodMs((Mood)i) >= 600);  // every mood has a length of its own
  CHECK(!owlHot(false, 45) && !owlHot(false, 62) && owlHot(false, 63));  // warm from charging is not hot
  CHECK(owlHot(true, 59) && !owlHot(true, 57));                          // once hot, it stays hot until it has cooled
  CHECK(!owlHot(false, -1) && !owlHot(true, -1) && !owlHot(true, 130));  // no reading, or nonsense, is not believed
  CHECK(owlMoodMs(OWL_FULL) > 0 && owlMoodMs(OWL_LOW) > 0 && owlMoodMs(OWL_CHARGING) > 0);
}

// What it does in each situation over many calm moments: only these moods, and each of them now and then.
static bool onlyAndAll(const Around& a, std::initializer_list<Mood> want) {
  Mind mind;
  unsigned seen = 0, wanted = 0;
  for (Mood m : want) wanted |= 1u << m;
  for (int i = 0; i < 36; i++) seen |= 1u << owlNext(mind, a);
  return seen == wanted;
}

TEST(whatComesFirstForTheOwl) {
  const uint32_t MINUTE = 60000;
  Around a = {};
  a.posture = Posture::Held;
  a.waiting = a.music = a.lateNight = a.lowBattery = true, a.untouchedMs = 60 * MINUTE;
  a.hot = a.faceDown = true, a.posture = Posture::UpsideDown;
  CHECK(onlyAndAll(a, {OWL_HOT}));
  a.hot = false;
  CHECK(onlyAndAll(a, {OWL_ASLEEP}));
  a.faceDown = false;
  CHECK(onlyAndAll(a, {OWL_CURIOUS, OWL_PLAYFUL}));
  a.posture = Posture::Flat;
  CHECK(onlyAndAll(a, {OWL_YAWN, OWL_ASLEEP}));
  a.posture = Posture::Held;
  CHECK(onlyAndAll(a, {OWL_CURIOUS, OWL_SURPRISED}));
  a.waiting = false;
  CHECK(onlyAndAll(a, {OWL_YAWN, OWL_ASLEEP}));  // late: the music does not count
  a.lateNight = false;
  CHECK(onlyAndAll(a, {OWL_GROOVE}));
  a.music = false;
  CHECK(onlyAndAll(a, {OWL_YAWN, OWL_ASLEEP}));
  a.usualHour = true;
  CHECK(onlyAndAll(a, {OWL_LOOKING, OWL_YAWN, OWL_ASLEEP}));  // you are usually here by now
  a.quietHour = true;
  CHECK(onlyAndAll(a, {OWL_YAWN, OWL_ASLEEP}));
}

TEST(theOwlGetsLonelyOnTime) {
  Mind mind;
  Around a = {};
  a.posture = Posture::Flat, a.untouchedMs = 10 * 60000u;
  mind.turn = 1;
  CHECK(owlNext(mind, a) == OWL_HAPPY);
  a.untouchedMs++, mind.turn = 1;
  CHECK(owlNext(mind, a) == OWL_YAWN);  // lying down, for more than ten minutes
  a.posture = Posture::Upright, a.untouchedMs = 20 * 60000u, mind.turn = 1;
  CHECK(owlNext(mind, a) == OWL_HAPPY);
  a.untouchedMs++, mind.turn = 1;
  CHECK(owlNext(mind, a) == OWL_YAWN);
}

TEST(theOwlShowsWhatIsGoingOn) {
  auto shows = [](const Around& a, Mood mood) {
    Mind mind;
    int times = 0;
    for (int i = 0; i < 36; i++) times += owlNext(mind, a) == mood;
    return times;
  };
  Around calm = {}, low = {}, busy = {}, full = {}, few = {};
  low.lowBattery = true, busy.working = true, full.unread = 5, few.unread = 4;
  CHECK(shows(low, OWL_SAD) == 18 && shows(calm, OWL_SAD) == 0);
  CHECK(shows(busy, OWL_FOCUSED) == 18 && shows(calm, OWL_FOCUSED) == 0);
  CHECK(shows(full, OWL_SIDE_EYE) > shows(calm, OWL_SIDE_EYE) && shows(few, OWL_SIDE_EYE) == shows(calm, OWL_SIDE_EYE));
}

TEST(everyWayUpHasARemark) {
  CHECK(owlPlaced(Posture::Flat, Posture::OnSide) == OWL_SIDE_EYE && owlPlaced(Posture::Flat, Posture::Upright) == OWL_HAPPY);
  CHECK(owlPlaced(Posture::Flat, Posture::FaceDown) == OWL_AWAKE && owlPlaced(Posture::Flat, Posture::Held) == OWL_AWAKE);
  for (int p = 0; p <= (int)Posture::Held; p++) CHECK(*postureName((Posture)p));
  Motion m;
  CHECK(!faceDown(m));
  m.z = -0.9f;
  CHECK(faceDown(m));
}

TEST(aLiftWakesOnlyASleeper) {
  Mind mind;
  CHECK(owlMoved(mind, Moved::No, OWL_ASLEEP, false, 1000) == OWL_ASLEEP);
  CHECK(owlMoved(mind, Moved::Lifted, OWL_FOCUSED, false, 1000) == OWL_FOCUSED);
  CHECK(owlMoved(mind, Moved::Lifted, OWL_YAWN, false, 1000) == OWL_PLAYFUL);
  CHECK(owlMoved(mind, Moved::Shaken, OWL_AWAKE, false, 1000) == OWL_DIZZY);
  CHECK(owlMoved(mind, Moved::Shaken, OWL_AWAKE, false, 1000 + 15001) == OWL_DIZZY);  // long after: forgotten
  CHECK(owlMoodMs(OWL_MOODS) == owlMoodMs(OWL_AWAKE));
}

TEST(theOwlSharesOutItsTime) {
  auto times = [](const Around& a, Mood mood) {
    Mind mind;
    int n = 0;
    for (int i = 0; i < 36; i++) n += owlNext(mind, a) == mood;
    return n;
  };
  Around late = {}, song = {}, alone = {};
  late.posture = song.posture = alone.posture = Posture::Held;
  late.lateNight = true, song.music = song.lively = true, alone.untouchedMs = 30 * 60000u, alone.usualHour = true;
  CHECK(times(late, OWL_YAWN) == 9 && times(late, OWL_ASLEEP) == 27);  // mostly asleep
  CHECK(times(song, OWL_PLAYFUL) == 12 && times(song, OWL_GROOVE) == 24);  // mostly listening
  CHECK(times(alone, OWL_LOOKING) == 12 && times(alone, OWL_YAWN) == 12);
}

TEST(aMoveCountsInEveryDirection) {
  struct {
    float x, y, z;
  } moves[] = {{0.3f, 0, 1}, {-0.3f, 0, 1}, {0, 0.3f, 1}, {0, -0.3f, 1}, {0, 0, 1.3f}, {0, 0, 0.7f}};
  for (auto& to : moves) {
    Motion m;
    motionFeed(m, 0, 0, 1, 0);
    CHECK(motionFeed(m, 0.1f, 0.1f, 0.9f, 3000) == Moved::No);  // a table that was bumped
    m = Motion();
    motionFeed(m, 0, 0, 1, 0);
    CHECK(motionFeed(m, to.x, to.y, to.z, 3000) == Moved::Lifted);
  }
}

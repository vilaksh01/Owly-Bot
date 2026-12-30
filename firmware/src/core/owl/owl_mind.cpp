// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/owl/owl_mind.h"

#include <math.h>

uint32_t owlMoodMs(Mood mood) {
  static const uint16_t MS[OWL_MOODS] = {4000, 900,  2400, 700,  1600, 900,  12000, 3500, 4000, 6000,
                                         2400, 2800, 3000, 2600, 2200, 3200, 3600,  3600, 5000, 6000, 3500, 5000, 4000};
  return mood < OWL_MOODS ? MS[mood] : MS[OWL_AWAKE];
}

Moved motionFeed(Motion& m, float ax, float ay, float az, uint32_t ms) {
  if (!m.started) {
    m.x = ax, m.y = ay, m.z = az;
    m.movedAt = ms;
    m.started = true;
    return Moved::No;
  }
  float force = sqrtf(ax * ax + ay * ay + az * az);
  float change = sqrtf((ax - m.x) * (ax - m.x) + (ay - m.y) * (ay - m.y) + (az - m.z) * (az - m.z));
  m.x += (ax - m.x) * 0.1f, m.y += (ay - m.y) * 0.1f, m.z += (az - m.z) * 0.1f;
  if (force > 1.8f) {
    m.movedAt = ms;
    return Moved::Shaken;
  }
  if (change < 0.22f) return Moved::No;
  bool wasStill = ms - m.movedAt > 2500;
  m.movedAt = ms;
  return wasStill ? Moved::Lifted : Moved::No;
}

Posture postureOf(const Motion& m) {
  if (m.z > 0.8f) return Posture::Flat;
  if (m.z < -0.8f) return Posture::FaceDown;
  if (fabsf(m.x) > 0.7f) return Posture::OnSide;
  if (m.y > 0.6f && m.z < 0.7f) return Posture::Upright;  // standing, or propped on a stand
  if (m.y < -0.6f && m.z < 0.7f) return Posture::UpsideDown;
  return Posture::Held;
}

const char* postureName(Posture p) {
  static const char* const names[] = {"flat", "face down", "upright", "upside down", "on its side", "held"};
  return names[(int)p];
}

Mood owlPlaced(Posture before, Posture now) {
  if (before == now || now == Posture::Held || before == Posture::Held) return OWL_AWAKE;  // being carried
  switch (now) {
    case Posture::UpsideDown: return OWL_DIZZY;  // hanging like a bat
    case Posture::OnSide: return OWL_SIDE_EYE;   // the world has turned
    case Posture::Upright: return OWL_HAPPY;     // stood up
    case Posture::Flat: return OWL_YAWN;         // laid down
    default: return OWL_AWAKE;                   // face down: it goes to sleep by itself
  }
}

// You are about, and nothing calls for anything in particular.
static Mood atEase(unsigned turn, const Around& a) {
  if (a.lowBattery && turn % 2) return OWL_SAD;
  if (a.working && turn % 2) return OWL_FOCUSED;
  if (a.unread >= 5 && turn % 3 == 0) return OWL_SIDE_EYE;
  static const Mood PLAY[] = {OWL_WINK_LEFT, OWL_HAPPY,    OWL_BLINK_TWICE, OWL_CURIOUS, OWL_WINK_RIGHT,
                              OWL_SIDE_EYE,  OWL_SURPRISED, OWL_LOVE,       OWL_YAWN};
  return PLAY[turn % (sizeof(PLAY) / sizeof(*PLAY))];
}

Mood owlNext(Mind& mind, const Around& a) {
  unsigned turn = mind.turn++;
  if (a.hot) return OWL_HOT;
  if (a.faceDown) return OWL_ASLEEP;
  if (a.posture == Posture::UpsideDown) return turn % 2 ? OWL_CURIOUS : OWL_PLAYFUL;  // the world looks new
  if (a.posture == Posture::Flat && a.untouchedMs > 10 * 60000u) return turn % 2 ? OWL_YAWN : OWL_ASLEEP;  // lying down, nobody about
  if (a.waiting) return turn % 2 ? OWL_CURIOUS : OWL_SURPRISED;
  if (a.music && !a.lateNight) return a.lively && turn % 3 == 0 ? OWL_PLAYFUL : OWL_GROOVE;  // now and then it cannot keep still
  if (a.lateNight || a.quietHour) return turn % 4 == 0 ? OWL_YAWN : OWL_ASLEEP;
  if (a.untouchedMs > 20 * 60000u) {
    if (turn % 3 == 0 && a.usualHour) return OWL_LOOKING;  // you are usually here by now
    return turn % 3 == 1 ? OWL_YAWN : OWL_ASLEEP;
  }
  return atEase(turn, a);
}

Mood owlMoved(Mind& mind, Moved moved, Mood now, bool lateNight, uint32_t ms) {
  if (moved == Moved::Shaken) {
    bool sameShake = mind.shakenAt && ms - mind.shakenAt < 1500;
    bool again = mind.shakenAt && ms - mind.shakenAt < 15000;
    if (sameShake) return now;
    mind.shakenAt = ms | 1;
    return again ? OWL_ANGRY : OWL_DIZZY;
  }
  if (moved != Moved::Lifted) return now;
  if (now == OWL_ASLEEP || now == OWL_YAWN) {  // woken: fun once, tiresome if you keep at it
    if (ms - mind.disturbedAt > 10 * 60000u) mind.disturbed = 0;
    mind.disturbedAt = ms;
    if (mind.disturbed < 250) mind.disturbed++;
    return mind.disturbed > 1 || lateNight ? OWL_GRUMPY : OWL_PLAYFUL;
  }
  if (now == OWL_GROOVE) return OWL_PLAYFUL;  // picked up in the middle of a song: it is carried along
  return now == OWL_AWAKE ? OWL_CURIOUS : now;
}

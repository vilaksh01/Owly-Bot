// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/pet_life.h"

#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>

#include "core/owl/pet_rules.h"
#include "core/state.h"

static struct Life {
  uint32_t tasks = 0, approvals = 0, pats = 0, messages = 0;
} life;
static Food food;
static uint32_t happyUntil = 0, curiousUntil = 0;

static void load() {
  static bool loaded = false;
  if (loaded) return;
  loaded = true;
  Preferences p;
  p.begin("owlypet", true);
  if (p.getBytesLength("life") == sizeof(life)) p.getBytes("life", &life, sizeof(life));
  if (p.getBytesLength("food") == sizeof(food)) p.getBytes("food", &food, sizeof(food));
  p.end();
}

template <typename T>
static void keep(const char* name, const T& what) {
  Preferences p;
  p.begin("owlypet", false);
  p.putBytes(name, &what, sizeof(what));
  p.end();
}

static uint32_t clockNow() { return st.clockSet ? (uint32_t)time(nullptr) : 0; }

void petEvent(PetEvent e) {
  static uint32_t messagesKept = 0, patCounted = 0;
  load();
  uint32_t now = millis();
  switch (e) {
    case PetEvent::TaskDone:
      life.tasks++, happyUntil = now + 4000;
      return keep("life", life);
    case PetEvent::Approved:
      life.approvals++, happyUntil = now + 2500;
      return keep("life", life);
    case PetEvent::Message:
      life.messages++, curiousUntil = now + 2500;
      if (now - messagesKept > 60000) messagesKept = now, keep("life", life);  // spare the flash
      return;
    case PetEvent::Pat:
      happyUntil = now + 1600;
      if (now - patCounted > 3000) life.pats++, patCounted = now, keep("life", life);  // affection counts, mashing does not
      return;
    case PetEvent::Snack:
      feed(food, clockNow());
      happyUntil = now + 2000;
      return keep("food", food);
  }
}

static uint32_t points() {
  load();
  return life.tasks * 5 + life.approvals * 3 + life.pats;
}
int petLevel() { return 1 + (int)sqrtf(points() / 12.0f); }
float petToNext() {
  int l = petLevel();
  float from = 12.0f * (l - 1) * (l - 1), to = 12.0f * l * l;
  return (points() - from) / (to - from);
}
int petFullness() {
  load();
  return fullness(food, clockNow());
}
bool petHappy() { return millis() < happyUntil; }
bool petCurious() { return millis() < curiousUntil; }

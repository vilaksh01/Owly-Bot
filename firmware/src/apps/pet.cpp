// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include <M5Unified.h>
#include <time.h>

#include "apps/apps.h"
#include "hal/fx.h"
#include "hal/power.h"
#include "services/friends.h"
#include "services/owl.h"
#include "services/pet_life.h"
#include "core/pet_rules.h"
#include "core/settings.h"
#include "hal/recorder.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static uint32_t dizzyUntil = 0, heartsAt = 0;

static lv_obj_t *stage, *moodLabel;
static String said;  // shown in place of the mood for a moment
static uint32_t saidUntil = 0;
static float lookX = 0, lookY = 0, lean = 0;

static const char* mood() {
  uint32_t now = millis();
  int running = 0, waiting = 0;
  for (auto& s : st.sessions) {
    running += s.used && s.state == "running";
    waiting += s.used && s.state == "waiting";
  }
  if (now < dizzyUntil) return "Dizzy";
  if (waiting) return "Needs you";
  if (petHappy()) return "Happy";
  if (recActive()) return "Listening";
  if (petCurious()) return "Curious";
  if (running) return "Working";
  if (cableIn()) return "Charging";
  if (batteryPercent() <= 15) return "Tired";
  if (petFullness() < 30) return "Hungry";
  if (st.clockSet) {
    time_t t = time(nullptr);
    struct tm m;
    localtime_r(&t, &m);
    if (owlAsleepAt(m.tm_hour, cfg.bedtime, cfg.owlSleep)) return "Sleepy";
  }
  return "Content";
}

static void heart(lv_layer_t* l, float x, float y, float k) {
  shape(l, x - 4 * k, y, 10 * k, 10 * k, SIGNAL);
  shape(l, x + 4 * k, y, 10 * k, 10 * k, SIGNAL);
  triangle(l, x - 8.6f * k, y + 2 * k, x + 8.6f * k, y + 2 * k, x, y + 12 * k, SIGNAL);
}

static void drawStage(lv_event_t* e) {
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float cx = (a.x1 + a.x2) / 2.0f, cy = (a.y1 + a.y2) / 2.0f + 2;
  uint32_t now = millis();
  String m = mood();

  OwlPose p = idlePose();
  p.carve = 0x0C0C0E;
  p.lookX = fmaxf(-1, fminf(1, lookX + p.lookX * 0.2f));
  p.lookY = lookY;
  p.lean = lean;
  p.happy = m == "Happy";
  p.dizzy = m == "Dizzy";
  p.alert = m == "Needs you";
  if (m == "Working") p.orbit = now | 1;
  if (m == "Happy") p.bob = -fabsf(sinf(now / 140.0f)) * 6, p.flap = fabsf(sinf(now / 90.0f)) * 7;
  if (m == "Needs you") p.flap = fabsf(sinf(now / 120.0f)) * 6;
  if (m == "Sleepy") p.open = 0.14f, p.bob = sinf(now / 900.0f) * 3;
  if (m == "Curious") p.open = 1, p.lean += sinf(now / 200.0f) * 3;
  if (m == "Charging") p.open = (now % 2400) < 1600 ? 1 : 0.4f;
  drawOwl(layer, cx, cy, 1.75f, p);

  if (m == "Sleepy")
    for (int i = 0; i < 3; i++) {
      float t = fmodf(now / 1800.0f + i / 3.0f, 1);
      dotText(layer, "Z", cx + 52 + t * 30, cy - 20 - t * 46, 1.5f + t * 2, 0x9C9CA6);
    }
  float since = (now - heartsAt) / 1100.0f;
  if (heartsAt && since < 1)
    for (int i = 0; i < 4; i++) {
      float side = i % 2 ? 1 : -1;
      heart(layer, cx + side * (52 + i * 9), cy + 10 - since * (60 + i * 12) + sinf(since * 9 + i) * 5,
            1.1f - since * 0.5f);
    }
}

static void pat() {
  uint32_t now = millis();
  heartsAt = now;
  petEvent(PetEvent::Pat);
  fxCall(OwlCall::Love);
}
static void onPat(lv_event_t*) { pat(); }

static void say(const String& words) {
  said = words;
  saidUntil = millis() + 2500;
}

static void onSnack(lv_event_t*) {
  if (petFullness() >= 95) return say("Full up");
  petEvent(PetEvent::Snack);
  say("Yum");
  fxCall(OwlCall::Playful);
}

// Each tap puts on the next thing you have; after the last, what it takes to get another.
static void onDress(lv_event_t*) {
  cfg.wear = wearNext(cfg.wear, petLevel(), friendsMet());
  settingsSave();
  fxTap();
  int locked = wearLocked(petLevel(), friendsMet());
  if (cfg.wear != WEAR_NONE || locked == WEARS) return say(wearName(cfg.wear));
  Earned needs = wearNeeds(locked);
  say(String(wearName(locked)) + ": " +
      (needs.met ? String("meet ") + needs.met + (needs.met > 1 ? " owls" : " owl") : String("level ") + needs.level));
}

static void build(lv_obj_t* scr) {
  stage = box(scr, 8, 30, 304, 168, 0x0C0C0E, 22);
  lv_obj_add_event_cb(stage, drawStage, LV_EVENT_DRAW_MAIN_END, nullptr);
  pressable(stage, onPat);
  struct Key {
    const char* text;
    int x, y;
    lv_event_cb_t tapped;
  };
  static const Key keys[] = {{"Dress", 6, 6, onDress},
                             {"Find owls", 208, 6, [](lv_event_t*) { friendsScan(); }},
                             {"Snack", 208, 126, onSnack}};
  for (const Key& key : keys) {
    lv_obj_t* b = button(stage, key.text, key.x, key.y, 90, 36, pal->raised, pal->text);
    lv_obj_set_ext_click_area(b, 6);
    pressable(b, key.tapped);
  }
  lv_obj_t* name = label(scr, petName(), &owlyFont16, pal->accent, 16, 202);
  lv_obj_update_layout(name);
  moodLabel = label(scr, mood(), &owlyFont16, pal->text, 24 + lv_obj_get_width(name), 202);
  lv_obj_align(label(scr, T("Level") + " " + String(petLevel()) + (owlDays() > 1 ? "  " + T("Day") + " " + String(owlDays()) : String()), &owlyFont14, pal->dim, 0, 0),
               LV_ALIGN_TOP_RIGHT, -16, 203);
  box(scr, 16, 226, 288, 6, pal->raised, 3);
  box(scr, 16, 226, max(6, (int)(288 * petToNext())), 6, SIGNAL, 3);
}

static void tick(uint32_t now) {
  if (!stage) return;
  float ax, ay, az;
  M5.Imu.update();
  if (M5.Imu.getAccel(&ax, &ay, &az)) {
    lookX += (fmaxf(-1, fminf(1, -ax * 2.2f)) - lookX) * 0.3f;  // eyes roll with the tilt
    lookY += (fmaxf(-1, fminf(1, (az - 0.6f) * 1.6f)) - lookY) * 0.3f;
    lean += (lookX * 9 - lean) * 0.2f;
    if (sqrtf(ax * ax + ay * ay + az * az) > 2.1f && now > dizzyUntil) {
      dizzyUntil = now + 2200;
      fxDecision(false);
    }
  }
  auto touch = M5.Touch.getDetail();
  if (M5.Touch.getCount() && touch.y > 30 && touch.y < 198) {  // watches your finger
    lookX = fmaxf(-1, fminf(1, (touch.x - 160) / 90.0f));
    lookY = fmaxf(-1, fminf(1, (touch.y - 90) / 70.0f));
    stayAwake();
  }
  static uint32_t last = 0;
  if (now - last < 33) return;
  last = now;
  lv_obj_invalidate(stage);
  String line = T(millis() < saidUntil ? said.c_str() : mood());
  if (line != lv_label_get_text(moodLabel)) lv_label_set_text(moodLabel, line.c_str());
}

const App petApp = {"Owly", build, tick, pat, nullptr, nullptr, false};

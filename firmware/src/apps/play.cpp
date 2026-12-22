// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Play: the launch page in everyday mode, and the controller screen in Play mode.
#include <M5Unified.h>

#include "apps/apps.h"
#include "hal/board.h"
#include "hal/fx.h"
#include "services/play.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static lv_obj_t* stage;  // where the object is drawn

// Rotate (x, y) by `a` around the middle of the stage.
struct Turn {
  float cx, cy, s, c, squash;
  float x(float px, float py) const { return cx + px * c - py * s; }
  float y(float px, float py) const { return cy + (px * s + py * c) * squash; }
};

static void line(lv_layer_t* l, const Turn& t, float x1, float y1, float x2, float y2, int w, uint32_t colour) {
  stroke(l, t.x(x1, y1), t.y(x1, y1), t.x(x2, y2), t.y(x2, y2), w, colour);
}
static void disc(lv_layer_t* l, const Turn& t, float x, float y, float d, uint32_t colour) {
  shape(l, t.x(x, y), t.y(x, y), d, d, colour);
}

static void drawObject(lv_layer_t* l, PlayObject object, float cx, float cy, const PlayState& s) {
  uint32_t ink = pal->text, dim = pal->raised, hot = SIGNAL, now = millis();
  float since = (now - s.flickAt) / 450.0f;
  bool fresh = s.flickAt && since < 1;
  float kick = fresh ? sinf(since * PI) : 0;

  switch (object) {
    case PlayObject::Wheel: {
      float a = s.steer * 1.6f;
      Turn t = {cx, cy, sinf(a), cosf(a), 1};
      for (int i = 0; i < 36; i++) {
        float u = i * PI / 18, v = (i + 1) * PI / 18;
        line(l, t, cosf(u) * 54, sinf(u) * 54, cosf(v) * 54, sinf(v) * 54, 13, ink);
      }
      line(l, t, -50, 0, 50, 0, 11, ink);
      line(l, t, 0, 0, 0, 50, 11, ink);
      disc(l, t, 0, 0, 30, hot);
      disc(l, t, 0, -54, 10, hot);
      break;
    }
    case PlayObject::Board: {
      float spin = 0, flip = 1, lift = 0;
      if (fresh) {
        lift = kick * 30;
        if (s.flick == Flick::SpinLeft) spin = -since * 2 * PI;
        if (s.flick == Flick::SpinRight) spin = since * 2 * PI;
        if (s.flick == Flick::Left || s.flick == Flick::Right) flip = cosf(since * 2 * PI);
      }
      float a = s.steer * 0.45f + spin - (s.flick == Flick::Up ? kick * 0.4f : 0);
      shape(l, cx, cy + 40, 130 - lift, 7, dim, 3);  // shadow
      Turn t = {cx, cy - lift, sinf(a), cosf(a), 1};
      line(l, t, -52, 0, 52, 0, max(3, (int)fabsf(26 * flip)), flip < 0 ? hot : ink);
      if (fabsf(flip) > 0.3f) line(l, t, -34, 0, 34, 0, max(2, (int)fabsf(6 * flip)), flip < 0 ? ink : hot);
      for (int side = -1; side <= 1; side += 2) {
        disc(l, t, side * 40, 20 * flip, 14, dim);
        disc(l, t, side * 40, 20 * flip, 6, ink);
      }
      break;
    }
    case PlayObject::Paddle: {
      float a = s.steer * 0.9f + kick * 1.5f;
      Turn t = {cx - kick * 26, cy, sinf(a), cosf(a), 1};
      line(l, t, 0, 24, 0, 56, 16, pal->warn);
      disc(l, t, 0, -14, 82, hot);
      disc(l, t, 0, -14, 68, 0xC9241C);
      shape(l, cx + 54 - kick * 90, cy - 34 + kick * 20, 18, 18, ink);
      break;
    }
    case PlayObject::Cue: {
      float a = s.steer * 0.7f - PI / 14;
      Turn t = {cx, cy, sinf(a), cosf(a), 1};
      float back = s.power * 34 - kick * 22;
      line(l, t, -86 - back, 0, 10 - back, 0, 8, pal->warn);
      line(l, t, 10 - back, 0, 18 - back, 0, 8, ink);
      disc(l, t, 34 + kick * 30, 0, 26, ink);
      disc(l, t, 34 + kick * 30, 0, 9, hot);
      shape(l, cx, cy + 52, 120, 8, dim, 4);
      shape(l, cx - 60 + 60 * s.power, cy + 52, max(8.0f, 120 * s.power), 8, hot, 4);
      break;
    }
    case PlayObject::Runner: {
      Turn t = {cx, cy, 0, 1, 1};
      static const Flick ways[] = {Flick::Up, Flick::Right, Flick::Down, Flick::Left};
      for (int i = 0; i < 4; i++) {
        float x = i == 1 ? 46 : i == 3 ? -46 : 0, y = i == 0 ? -38 : i == 2 ? 38 : 0;
        uint32_t c = fresh && s.flick == ways[i] ? hot : dim;
        disc(l, t, x, y, fresh && s.flick == ways[i] ? 36 + kick * 8 : 34, c);
        float ux = x ? x / fabsf(x) : 0, uy = y ? y / fabsf(y) : 0;
        triangle(l, cx + x + ux * 9, cy + y + uy * 9, cx + x - uy * 8 - ux * 4, cy + y - ux * 8 - uy * 4,
                 cx + x + uy * 8 - ux * 4, cy + y + ux * 8 - uy * 4, ink);
      }
      break;
    }
    case PlayObject::Mouse: {
      float ox = s.steer * 16, oy = -s.tilt * 12;  // the picture follows the lean
      Turn t = {cx + ox, cy + oy, 0, 1, 1};
      shape(l, t.cx, t.cy, 76, 108, ink, 36);
      shape(l, t.cx - 19, t.cy - 34, 34, 36, s.b ? hot : dim, 8);  // left key
      shape(l, t.cx + 19, t.cy - 34, 34, 36, s.a ? hot : dim, 8);  // right key
      shape(l, t.cx, t.cy - 28, 10, 26, s.scroll ? hot : dim, 5);  // wheel
      break;
    }
    default: {  // plane
      float a = s.steer * 0.9f + (fresh ? since * 2 * PI : 0);
      Turn t = {cx, cy + s.tilt * -14, sinf(a), cosf(a), 1};
      line(l, t, -66, 6, 66, 6, 12, ink);
      line(l, t, 0, -40, 0, 38, 18, ink);
      line(l, t, -24, 34, 24, 34, 9, ink);
      disc(l, t, 0, -22, 12, hot);
      break;
    }
  }
}

static void onDraw(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float cx = (a.x1 + a.x2) / 2.0f, cy = (a.y1 + a.y2) / 2.0f;
  drawObject(lv_event_get_layer(e), playObject(), cx, cy, playState());
}

// ---------------------------------------------------------------- controls
static void saveGame(const String& name) { playSetGame(name); }
static void onName(lv_event_t*) { typeText("Select game", playGame(), 28, saveGame); }
static void onOutput(lv_event_t*) {
  playSetOutput((PlayOutput)(((int)playOutput() + 1) % (int)PlayOutput::COUNT));
  rebuildPage();
}
static void onObject(lv_event_t*) {
  playSetObject((PlayObject)(((int)playObject() + 1) % (int)PlayObject::COUNT));
  rebuildPage();
}
static void onExit(lv_event_t*) { playModeSwitch(false); }
static void onStart(lv_event_t*) { playModeSwitch(true); }

static String shownGame;
static int shownObject = -1;

static void build(lv_obj_t* scr) {
  stage = nullptr;
  if (!playModeActive()) {
    lv_obj_t* art = iconTile(scr, 112, 42, 96, SIGNAL, Icon::Play);
    (void)art;
    lv_obj_align(label(scr, "Motion controller", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 148);
    lv_obj_align(label(scr, String("Pairs as Owly Play ") + board::unitTag(), &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0,
                 172);
    pressable(button(scr, "Start", 60, BOTTOM - KEY_H, 200, KEY_H, pal->accent, PAPER), onStart);
    return;
  }
  shownGame = playGame();
  shownObject = (int)playObject();
  lv_obj_t* game = box(scr, 8, 31, 196, 34, pal->card, 17);
  label(game, shownGame.length() ? shownGame : String("Game name"), &owlyFont14, pal->text, 14, 9,
        150);
  label(game, LV_SYMBOL_EDIT, &owlyFont14, pal->dim, 170, 9);
  pressable(game, onName);
  pressable(button(scr, playOutputName(playOutput()), 210, 31, 102, 34, pal->card, pal->text), onOutput);

  stage = box(scr, 8, 70, 304, 126, pal->bg, 0);
  lv_obj_add_event_cb(stage, onDraw, LV_EVENT_DRAW_MAIN_END, nullptr);
  pressable(button(scr, playObjectName(playObject()), 8, BOTTOM - 36, 148, 36, pal->card, pal->text), onObject);
  pressable(button(scr, "Exit Play", 164, BOTTOM - 36, 148, 36, pal->raised, pal->accent), onExit);
}

static void tick(uint32_t now) {
  if (!playModeActive()) return;
  stayAwake();
  if (M5.BtnB.wasHold()) playModeSwitch(false);
  else if (M5.BtnB.wasClicked()) {
    playRecentre();
    fxTap();
  }
  auto touch = M5.Touch.getDetail();
  playTouch(M5.Touch.getCount() && touch.y > 70 && touch.y < 196);
  if (playGame() != shownGame || (int)playObject() != shownObject) rebuildPage();
  static uint32_t last = 0;
  if (stage && now - last >= 25) {
    last = now;
    lv_obj_invalidate(stage);
  }
}

const App playApp = {"Play", build, tick, nullptr, nullptr, nullptr, false};

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Play: the launch page, and the controller screen while you play.
#include <M5Unified.h>

#include "apps/apps.h"
#include "core/pointer.h"
#include "core/state.h"
#include "hal/fx.h"
#include "services/play.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static lv_obj_t* stage;  // where the object is drawn
static lv_obj_t *leftKey, *rightKey, *strip, *pullKey, *pad;  // what the screen offers to press
static lv_obj_t* dot;  // where your finger is on the pad

// M5Unified holds a finger still until it has gone this far. A touchpad wants every pixel; keys do not care.
static const int KEY_SLOP = 8, PAD_SLOP = 1, DOT = 36;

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

static void drawBoard(lv_layer_t* l, float cx, float cy, const PlayState& s, float since, float kick, bool fresh) {
  uint32_t ink = pal->text, dim = pal->raised, hot = SIGNAL;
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
}

static void drawRunner(lv_layer_t* l, float cx, float cy, const PlayState& s, float kick, bool fresh) {
  uint32_t ink = pal->text, dim = pal->raised, hot = SIGNAL;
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
    case PlayObject::Board: drawBoard(l, cx, cy, s, since, kick, fresh); break;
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
      float back = s.power * 60 - kick * 22;
      line(l, t, -86 - back, 0, 10 - back, 0, 8, pal->warn);
      line(l, t, 10 - back, 0, 18 - back, 0, 8, ink);
      disc(l, t, 34 + kick * 30, 0, 26, ink);
      disc(l, t, 34 + kick * 30, s.spin * 8, 9, hot);  // where the cue will meet the ball
      shape(l, cx, cy + 52, 120, 8, dim, 4);
      shape(l, cx - 60 + 60 * s.power, cy + 52, max(8.0f, 120 * s.power), 8, hot, 4);
      break;
    }
    case PlayObject::Runner: drawRunner(l, cx, cy, s, kick, fresh); break;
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
  if (playObject() == PlayObject::Cue) cx += 26;  // room to draw back
  if (playObject() == PlayObject::Paddle) cy -= 4;  // its handle is longer than its head
  drawObject(lv_event_get_layer(e), playObject(), cx, cy, playState());
}

// ---------------------------------------------------------------- controls
static void saveGame(const String& name) { playSetGame(name); }
static void onName(lv_event_t*) { typeText("Select game", playGame(), 28, saveGame); }
static void onDevice(lv_event_t*) {
  playNextDevice();
  rebuildPage();
}
static void onObject(lv_event_t*) {
  playSetObject((PlayObject)(((int)playObject() + 1) % (int)PlayObject::COUNT));
  rebuildPage();
}
static void onExit(lv_event_t*) {
  M5.Touch.setFlickThresh(KEY_SLOP);
  playModeSwitch(false);
  rebuildPage();
}
static void onStart(lv_event_t*) {
  playModeSwitch(true);
  rebuildPage();
}

// Whoever is being controlled, by name.
static String targetName() {
  for (auto& d : st.devices)
    if (d.used && d.conn == st.target) return d.name;
  return "";
}

// What the screen was built from, to know when to build it again.
static String drawnFrom() {
  return targetName() + '\n' + playGame() + '\n' + (int)playObject() + ' ' + (int)playOutput();
}
static String shown;

static void build(lv_obj_t* scr) {
  stage = leftKey = rightKey = strip = pullKey = pad = dot = nullptr;
  M5.Touch.setFlickThresh(KEY_SLOP);
  shown = drawnFrom();
  String name = targetName();
  if (!playModeActive()) {
    lv_obj_t* art = iconTile(scr, 112, 42, 96, SIGNAL, Icon::Play);
    (void)art;
    lv_obj_align(label(scr, "Motion controller", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 148);
    lv_obj_align(label(scr, name.length() ? name : String("Waiting"), &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0,
                 172);
    pressable(button(scr, "Start", 60, BOTTOM - KEY_H, 200, KEY_H, pal->accent, PAPER), onStart);
    return;
  }
  // Across the top: who you control (tap for the next one), how, and the way out.
  lv_obj_t* who = box(scr, MARGIN, 31, 150, 34, pal->card, 17);
  label(who, name.length() ? name : String("Waiting"), &owlyFont14, name.length() ? pal->text : pal->dim, 14, 9, 124);
  pressable(who, onDevice);
  pressable(button(scr, playObjectName(playObject()), 164, 31, 100, 34, pal->card, pal->text), onObject);
  pressable(button(scr, LV_SYMBOL_CLOSE, 270, 31, 42, 34, pal->raised, pal->accent), onExit);

  if (playOutput() == PlayOutput::Mouse) {  // a touchpad, a strip to scroll, and two buttons
    pad = box(scr, MARGIN, 71, 256, 109, pal->card, 18);
    strip = box(scr, 268, 71, 44, 109, pal->raised, 18);
    label(strip, LV_SYMBOL_UP, &owlyFont14, pal->dim, 15, 10);
    for (int i = 0; i < 3; i++) box(strip, 12, 45 + i * 8, 20, 3, pal->dim, 1);
    label(strip, LV_SYMBOL_DOWN, &owlyFont14, pal->dim, 15, 83);
    leftKey = box(scr, MARGIN, BOTTOM - 46, 150, 46, pal->card, 18);
    lv_obj_center(label(leftKey, "Left", &owlyFont20, pal->text, 0, 0));
    rightKey = box(scr, 162, BOTTOM - 46, 150, 46, pal->card, 18);
    lv_obj_center(label(rightKey, "Right", &owlyFont20, pal->text, 0, 0));
    dot = box(scr, 0, 0, DOT, DOT, pal->accent, LV_RADIUS_CIRCLE);
    lv_obj_set_style_bg_opa(dot, LV_OPA_60, 0);
    lv_obj_set_hidden(dot, true);
    M5.Touch.setFlickThresh(PAD_SLOP);
    return;
  }
  bool cue = playObject() == PlayObject::Cue;
  stage = box(scr, MARGIN, 66, cue ? 224 : 304, 122, pal->bg, 0);
  lv_obj_add_event_cb(stage, onDraw, LV_EVENT_DRAW_MAIN_END, nullptr);
  if (cue) {
    pullKey = box(scr, 236, 72, 76, 112, pal->card, 18);
    lv_obj_center(label(pullKey, "Pull", &owlyFont20, pal->text, 0, 0));
  }
  String game = playGame();
  pressable(button(scr, game.length() ? String(LV_SYMBOL_EDIT " ") + game : String(LV_SYMBOL_EDIT), MARGIN,
                   BOTTOM - KEY_H, 304, KEY_H, pal->card, pal->text),
            onName);
}

// Restyling always redraws, so only do it when the colour really changes.
static void lit(lv_obj_t* key, bool on, uint32_t off) {
  lv_color_t colour = lv_color_hex(on ? pal->accent : off);
  if (!lv_color_eq(lv_obj_get_style_bg_color(key, LV_PART_MAIN), colour)) lv_obj_set_style_bg_color(key, colour, 0);
}

static bool within(lv_obj_t* key, int x, int y) {
  if (!key) return false;
  lv_area_t a;
  lv_obj_get_coords(key, &a);
  return x >= a.x1 && x <= a.x2 && y >= a.y1 && y <= a.y2;
}

// The dot follows the finger, kept inside the pad. Moving it redraws only two small squares.
static void showDot(bool on, int x, int y) {
  if (!dot) return;
  if (on) {
    lv_area_t a;
    lv_obj_get_coords(pad, &a);
    lv_obj_set_pos(dot, constrain(x - DOT / 2, (int)a.x1, (int)a.x2 - DOT + 1),
                   constrain(y - DOT / 2, (int)a.y1, (int)a.y2 - DOT + 1));
  }
  if (on == lv_obj_is_hidden(dot)) lv_obj_set_hidden(dot, !on);
}

// Every finger counts, by where it came down: hold Left and slide, or aim with one and pull with another.
static void fingers() {
  bool left = false, right = false, scrolling = false, pull = false, other = false;
  bool onPad = false;
  int dx = 0, dy = 0, atX = 0, atY = 0;
  static int scrolled = 0;  // pixels on the strip not yet turned into wheel steps
  for (int i = 0; i < (int)M5.Touch.getCount(); i++) {
    auto t = M5.Touch.getDetail(i);
    if (within(pad, t.base_x, t.base_y)) {
      if (t.isPressed()) dx += t.deltaX(), dy += t.deltaY(), onPad = true, atX = t.x, atY = t.y;
      if (t.wasReleased() && padTap(t.distanceX(), t.distanceY(), millis() - t.base_msec)) playClick();
    } else if (!t.isPressed()) {
      continue;
    } else if (within(strip, t.base_x, t.base_y)) {
      scrolling = true;
      scrolled += t.deltaY();
    } else if (within(leftKey, t.base_x, t.base_y)) {
      left = true;
    } else if (within(rightKey, t.base_x, t.base_y)) {
      right = true;
    } else if (within(pullKey, t.base_x, t.base_y)) {
      pull = true;
    } else if (within(stage, t.base_x, t.base_y)) {
      other = true;
    }
  }
  showDot(onPad, atX, atY);
  if (!scrolling) scrolled = 0;
  int wheel = -scrolled / 8;  // drag up to scroll up
  scrolled += wheel * 8;
  playTouch(other);
  playMouse(left, right, wheel, dx, dy);
  playPull(pull);
  if (leftKey) {
    const PlayState& s = playState();
    lit(leftKey, s.b, pal->card);
    lit(rightKey, s.a, pal->card);
    lit(strip, scrolling, pal->raised);
  }
  if (pullKey) lit(pullKey, pull, pal->card);
}

// The picture is drawn again only when what it shows has moved.
static void animate(uint32_t now) {
  static float steer = 0, tilt = 0, power = 0;
  static uint32_t last = 0;
  if (!stage || now - last < 30) return;
  const PlayState& s = playState();
  bool flicking = s.flickAt && now - s.flickAt < 500;
  if (!flicking && fabsf(s.steer - steer) < 0.015f && fabsf(s.tilt - tilt) < 0.03f && fabsf(s.power - power) < 0.02f)
    return;
  last = now;
  steer = s.steer, tilt = s.tilt, power = s.power;
  lv_obj_invalidate(stage);
}

static void tick(uint32_t now) {
  static uint32_t checked = 0;
  if (now - checked >= 150) {
    checked = now;
    if (drawnFrom() != shown) rebuildPage();
  }
  if (!playModeActive()) return;
  stayAwake();
  if (uiCovered()) return;  // the circles and the glass belong to what is on top
  if (M5.BtnB.wasHold()) {
    onExit(nullptr);
    return;
  }
  if (M5.BtnB.wasClicked()) {
    playRecentre();
    fxTap();
  }
  fingers();
  animate(now);
}

const App playApp = {"Play", build, tick, nullptr, nullptr, nullptr, false};

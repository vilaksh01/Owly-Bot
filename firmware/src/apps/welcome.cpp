// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "apps/welcome.h"

#include <math.h>

#include "apps/apps.h"
#include "core/settings.h"
#include "core/state.h"
#include "hal/fx.h"
#include "net/ble.h"
#include "net/net.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

namespace {
enum Step : int { HELLO, NAMES, PAIR, WIFI_STEP, READY };

const int FOOT = BOTTOM - KEY_H, WIDE = 320 - 2 * MARGIN;
const uint32_t GLASS = 0x0C0C0E;  // the owl is always seen on dark glass, whatever the theme

lv_obj_t *layer = nullptr, *stage = nullptr;
lv_timer_t *watch = nullptr, *motion = nullptr;
int step = HELLO;
bool away = false, wentAway = false, wasOnline = false;  // the Wi-Fi screen has the display
bool linkedBefore = false;                               // as the pairing page was opened
uint32_t pageAt = 0, joinedAt = 0;

void draw();

void finish() {
  if (watch) lv_timer_delete(watch);
  if (motion) lv_timer_delete(motion);
  watch = motion = nullptr;
  if (layer) lv_obj_delete_async(layer);
  layer = stage = nullptr;
  away = false;
  cfg.welcomed = true;
  settingsSave();
  st.dirty = true;
}

int linked() { return (st.phone ? 1 : 0) + (st.computers ? 2 : 0); }

void go(int to) {
  step = to;
  if (step == PAIR) linkedBefore = linked(), joinedAt = 0;
  if (step == READY) fxCall(OwlCall::Love);
  draw();
}
void onBack(lv_event_t*) { go(step - 1); }
void onNext(lv_event_t*) { step == READY ? finish() : go(step + 1); }

// ---- text that eases into place, one line after another ----
void slide(void* o, int32_t v) { lv_obj_set_style_translate_y((lv_obj_t*)o, v, 0); }
void fade(void* o, int32_t v) { lv_obj_set_style_text_opa((lv_obj_t*)o, (lv_opa_t)v, 0); }
void rise(lv_obj_t* o, uint32_t after) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_delay(&a, after);
  lv_anim_set_duration(&a, 320);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_set_values(&a, 10, 0);
  lv_anim_set_exec_cb(&a, slide);
  lv_anim_start(&a);
  lv_obj_set_style_text_opa(o, LV_OPA_TRANSP, 0);
  lv_anim_set_values(&a, 0, 255);
  lv_anim_set_exec_cb(&a, fade);
  lv_anim_start(&a);
}
void words(int y, const String& text, const lv_font_t* font, uint32_t colour, uint32_t after = 0) {
  lv_obj_t* l = label(layer, text, font, colour, 0, 0);
  lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
  rise(l, after);
}

lv_obj_t* key(const String& text, int x, int y, int w, int h, uint32_t fill, uint32_t ink, lv_event_cb_t tapped) {
  lv_obj_t* b = button(layer, text, x, y, w, h, fill, ink);
  pressable(b, tapped);
  return b;
}
// The quiet way out on the left, the way on on the right.
void footer(const char* leave, lv_event_cb_t left, const char* next) {
  key(leave, MARGIN, FOOT, 96, KEY_H, pal->bg, pal->dim, left);
  key(next, MARGIN + 104, FOOT, WIDE - 104, KEY_H, pal->accent, PAPER, onNext);
}
void progress() {
  for (int i = 0; i < READY - 1; i++)
    box(layer, 160 - (READY - 1) * 6 + i * 12, 6, i == step - 1 ? 8 : 4, 4, i < step ? pal->accent : pal->raised,
        LV_RADIUS_CIRCLE);
}

// ---- what is alive on each page ----
void heart(lv_layer_t* l, float x, float y, float k) {
  shape(l, x - 4 * k, y, 10 * k, 10 * k, SIGNAL);
  shape(l, x + 4 * k, y, 10 * k, 10 * k, SIGNAL);
  triangle(l, x - 8.6f * k, y + 2 * k, x + 8.6f * k, y + 2 * k, x, y + 12 * k, SIGNAL);
}

void drawStage(lv_event_t* e) {
  lv_layer_t* l = lv_event_get_layer(e);
  float t = (millis() - pageAt) / 1000.0f;
  OwlPose p = idlePose();
  p.carve = GLASS;
  if (step == HELLO) {  // it wakes, looks about, and is glad to see you
    shape(l, 160, 70, 120, 120, GLASS, LV_RADIUS_CIRCLE);
    if (t < 0.6f) p.open = 0.08f;
    else if (t < 1.0f) p.open = (t - 0.6f) * 2.5f;
    else if (t < 2.6f) p.open = 1, p.lookX = sinf((t - 1.0f) * 3.9f);
    else p.happy = fmodf(t, 5) < 1.4f;
    drawOwl(l, 160, 74, 1.35f, p);
  } else if (step == PAIR) {  // dots circle it while it waits to be found, and close up once it is
    bool met = linked();
    shape(l, 160, 68, 80, 80, GLASS, LV_RADIUS_CIRCLE);
    const int dots = 28;
    for (int i = 0; i < dots; i++) {
      float a = i * 6.2832f / dots + (met ? 0 : t * 0.9f);
      float wave = met ? 1 : 0.5f + 0.5f * sinf(a * 3 - t * 4);
      float r = 50 + (met ? 0 : 3 * sinf(a * 2 + t * 2)), size = 2.5f + 3 * wave;
      shape(l, 160 + cosf(a) * r, 68 + sinf(a) * r, size, size, SIGNAL);
    }
    p.happy = met;
    drawOwl(l, 160, 70, 0.9f, p);
  } else if (step == WIFI_STEP) {
    bool on = netOnline();
    for (int i = 0; i < 3; i++) {
      bool lit = on || (int)(t * 2.5f) % 4 > i;
      lv_draw_arc_dsc_t arc;
      lv_draw_arc_dsc_init(&arc);
      arc.color = hex(lit ? pal->accent : pal->raised);
      arc.width = 6;
      arc.rounded = 1;
      arc.center = {160, 74};
      arc.radius = (uint16_t)(20 + i * 16);
      arc.start_angle = 225, arc.end_angle = 315;
      lv_draw_arc(l, &arc);
    }
    shape(l, 160, 72, 11, 11, pal->accent, LV_RADIUS_CIRCLE);
  } else if (step == READY) {
    shape(l, 160, 60, 104, 104, GLASS, LV_RADIUS_CIRCLE);
    p.happy = true, p.bob = -fabsf(sinf(t * 5)) * 4, p.flap = fabsf(sinf(t * 9)) * 6;
    drawOwl(l, 160, 64, 1.15f, p);
    for (int i = 0; i < 6; i++) {
      float u = fmodf(t / 1.6f + i / 6.0f, 1), side = i % 2 ? 1 : -1;
      heart(l, 160 + side * (66 + (i / 2) * 22), 100 - u * 84, 0.9f - u * 0.5f);
    }
  }
}

void addStage(int height) {
  stage = box(layer, 0, 12, 320, height, 0, 0);
  lv_obj_set_style_bg_opa(stage, LV_OPA_TRANSP, 0);
  lv_obj_set_pos(stage, 0, 0);
  lv_obj_set_height(stage, height);
  lv_obj_add_event_cb(stage, drawStage, LV_EVENT_DRAW_MAIN_END, nullptr);
}

// ---- the pages ----
void hello() {
  addStage(132);
  words(134, "Hello, I'm Owly", &owlyFont20, pal->text, 700);
  words(163, "Let's get to know each other", &owlyFont14, pal->dim, 950);
  key("Skip", MARGIN, FOOT, 96, KEY_H, pal->bg, pal->dim, [](lv_event_t*) { finish(); });
  key("Start", MARGIN + 104, FOOT, WIDE - 104, KEY_H, pal->accent, PAPER, onNext);
}

// One row of a grouped list: what it is on the left, what it says now on the right.
lv_obj_t* row(lv_obj_t* group, int i, const char* name, lv_event_cb_t tapped) {
  lv_obj_t* r = box(group, 0, i * 44, WIDE, 44, pal->card, 0);
  lv_obj_set_style_bg_color(r, hex(pal->raised), LV_STATE_PRESSED);
  label(r, name, &owlyFont16, pal->text, 16, 13);
  if (i) box(group, 16, i * 44, WIDE - 16, 1, pal->raised, 0);
  pressable(r, tapped);
  return r;
}
void value(lv_obj_t* r, const String& text, uint32_t colour) {
  lv_obj_t* v = label(r, text, &owlyFont16, colour, 0, 0, 160);
  lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, 0);
  lv_obj_align(v, LV_ALIGN_RIGHT_MID, -16, 0);
}

void names() {
  progress();
  words(18, "Who are we?", &owlyFont20, pal->text);
  lv_obj_t* group = box(layer, MARGIN, 48, WIDE, 132, pal->card, 16);
  lv_obj_set_style_clip_corner(group, true, 0);
  lv_obj_t* you = row(group, 0, "Your name", [](lv_event_t*) {
    typeText("Your name", cfg.owner, sizeof(cfg.owner) - 1, [](const String& s) {
      strlcpy(cfg.owner, s.c_str(), sizeof(cfg.owner));
      draw();
    });
  });
  value(you, cfg.owner[0] ? String(cfg.owner) : String("Add"), cfg.owner[0] ? pal->dim : pal->accent);
  lv_obj_t* owl = row(group, 1, "Owl's name", [](lv_event_t*) {
    typeText("Name your owl", petName(), sizeof(cfg.pet) - 1, [](const String& s) {
      strlcpy(cfg.pet, s.c_str(), sizeof(cfg.pet));
      draw();
    });
  });
  value(owl, petName(), pal->dim);
  lv_obj_t* meet = row(group, 2, "Meet owls nearby", [](lv_event_t*) {
    cfg.meet = !cfg.meet;
    draw();
  });
  lv_obj_t* track = box(meet, WIDE - 62, 10, 46, 26, cfg.meet ? pal->accent : pal->raised, LV_RADIUS_CIRCLE);
  box(track, cfg.meet ? 23 : 3, 3, 20, 20, PAPER, LV_RADIUS_CIRCLE);
  footer("Back", onBack, "Next");
}

// Pairing Bluetooth needs no lesson: the name to pick, and the one question a phone asks.
void pair() {
  progress();
  addStage(124);
  bool met = linked();
  words(126, bleName(), &owlyFont20, pal->text);
  if (met) {
    words(156, "Connected", &owlyFont16, pal->accent);
  } else {
    words(152, "Choose this in Bluetooth settings", &owlyFont14, pal->dim, 150);
    words(170, "Allow notifications if asked", &owlyFont14, pal->dim, 300);
  }
  footer("Back", onBack, met ? "Next" : "Skip");
}

void wifi() {
  progress();
  addStage(84);
  bool on = netOnline();
  words(86, "Wi-Fi", &owlyFont20, pal->text);
  words(113, on ? ("Joined " + netName()).substring(0, 34) : String("For my web page, time and updates"), &owlyFont14,
        on ? pal->accent : pal->dim, 150);
  key(on ? "Change network" : "Choose a network", 60, 138, 200, 40, pal->raised, pal->text, [](lv_event_t*) {
    away = true, wentAway = false, wasOnline = netOnline();  // that screen does this properly
    lv_obj_delete_async(layer);
    layer = stage = nullptr;
    openPage(WIFI);
  });
  footer("Back", onBack, on ? "Next" : "Skip");
}

void ready() {
  addStage(116);
  words(118, cfg.owner[0] ? String("All set, ") + cfg.owner : String("You're all set"), &owlyFont20, pal->text, 100);
  words(146, "Swipe down, top right: controls", &owlyFont14, pal->dim, 300);
  words(164, "Middle circle: apps", &owlyFont14, pal->dim, 450);
  key("Done", 60, FOOT, 200, KEY_H, pal->accent, PAPER, onNext);
}

void draw() {
  static int shownStep = -1;
  lv_obj_t* old = layer;
  stage = nullptr;
  if (step != shownStep) shownStep = step, pageAt = millis();  // a redraw does not start it over
  layer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(layer, true);
  static void (*const PAGES[])() = {hello, names, pair, wifi, ready};
  PAGES[step]();
  lv_obj_move_background(layer);  // the keyboard and pairing codes stay above
  if (old) lv_obj_delete_async(old);  // one of its keys may be what called us
}

void tick(lv_timer_t*) {
  if (away) {
    if (currentPage() == WIFI) {
      wentAway = true;
      if (!wasOnline && netOnline()) openPage(HOME);  // joined: setup carries on
    } else if (wentAway) {
      away = false, go(WIFI_STEP);
    }
    return;
  }
  if (step != PAIR) return;
  stayAwake();
  static int shown = 0;
  if (linked() != shown) {
    shown = linked();
    if (shown && !linkedBefore) joinedAt = millis() | 1, fxCall(OwlCall::Love);
    draw();
  }
  if (joinedAt && millis() - joinedAt > 2500) joinedAt = 0, go(WIFI_STEP);  // a moment to enjoy it
}
}  // namespace

void welcomeShow() {
  if (watch) return;
  step = HELLO;
  pageAt = millis();
  draw();
  watch = lv_timer_create(tick, 500, nullptr);
  motion = lv_timer_create(
      [](lv_timer_t*) {
        if (stage) lv_obj_invalidate(stage);
      },
      50, nullptr);
  fxCall(OwlCall::Hello);
}

bool welcomeActive() { return layer != nullptr; }

void welcomeKey(int circle) {
  if (!layer) return;
  if (circle == 0 && step > HELLO) go(step - 1);
  if (circle == 2) step == READY ? finish() : go(step + 1);
}

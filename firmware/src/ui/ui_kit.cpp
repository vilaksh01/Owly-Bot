// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/ui_kit.h"

#include "core/lang.h"
#include "core/settings.h"
#include "hal/fx.h"
#include "hal/saving.h"
#include "ui/emoji.h"
#include "ui/fonts.h"

static lv_theme_t *librarys, *ours;  // ours adds nothing to the library's, but can be told to leave it out: see bare()

void applyTheme() {
  themeChoose();
  lv_display_t* d = lv_display_get_default();
  librarys = lv_theme_default_init(d, hex(pal->accent), hex(pal->accent), darkTheme(), &owlyFont14);
  if (!ours) ours = lv_theme_create();
  lv_theme_copy(ours, librarys);
  lv_theme_set_apply_cb(ours, nullptr);
  lv_theme_set_parent(ours, librarys);
  lv_display_set_theme(d, ours);
}

// ---------------------------------------------------------------- widgets
String T(const char* english) { return tr(english, cfg.lang); }

// A piece with no look yet: the library's would only be replaced.
static lv_obj_t* bare(lv_obj_t* (*create)(lv_obj_t*), lv_obj_t* parent) {
  lv_theme_set_parent(ours, nullptr);
  lv_obj_t* o = create(parent);
  lv_theme_set_parent(ours, librarys);
  lv_obj_enable_style_refresh(false);  // until styled(): the library works each property out as it is set
  return o;
}

static void styled(lv_obj_t* o) {
  lv_obj_enable_style_refresh(true);
  lv_obj_refresh_style(o, LV_PART_MAIN, LV_STYLE_PROP_ANY);
}

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour, int radius) {
  lv_obj_t* o = bare(lv_obj_create, parent);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, hex(colour), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius, 0);
  styled(o);
  lv_obj_set_scrollable(o, false);
  lv_obj_set_clickable(o, false);
  return o;
}

lv_obj_t* label(lv_obj_t* parent, const String& s, const lv_font_t* font, uint32_t colour, int x, int y,
                int width) {
  lv_obj_t* l = bare(lv_label_create, parent);
  const char* shown = tr(s.c_str(), cfg.lang);  // in the chosen language, when there are words for it
  lv_obj_set_style_text_font(l, hasEmoji(shown) ? withEmoji(font) : font, 0);
  lv_obj_set_style_text_color(l, hex(colour), 0);
  lv_obj_set_pos(l, x, y);
  if (width) {
    lv_obj_set_size(l, width, lv_font_get_line_height(font));
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
  }
  styled(l);
  lv_label_set_text(l, shown);
  return l;
}

bool Words::say(const String& s) {
  if (!label || s == said) return false;
  said = s;
  const char* shown = tr(s.c_str(), cfg.lang);
  const lv_font_t* right = hasEmoji(shown) ? withEmoji(font) : font;
  if (lv_obj_get_style_text_font(label, LV_PART_MAIN) != right) lv_obj_set_style_text_font(label, right, 0);
  lv_label_set_text(label, shown);
  return true;
}

struct Confirm {
  lv_obj_t* text;
  String label, sure;
  lv_event_cb_t confirmed;
  lv_timer_t* revert;
  lv_color_t fill;  // to go back to
};

static void disarm(lv_obj_t* b) {
  Confirm* c = (Confirm*)lv_obj_get_user_data(b);
  if (c->revert) lv_timer_delete(c->revert);
  c->revert = nullptr;
  lv_label_set_text(c->text, c->label.c_str());
  lv_obj_set_style_bg_color(b, c->fill, 0);
  lv_obj_set_style_text_color(c->text, hex(pal->accent), 0);
}
static void onRevert(lv_timer_t* t) { disarm((lv_obj_t*)lv_timer_get_user_data(t)); }

static void onConfirmEvent(lv_event_t* e) {
  lv_obj_t* b = (lv_obj_t*)lv_event_get_current_target(e);
  Confirm* c = (Confirm*)lv_obj_get_user_data(b);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    if (c->revert) lv_timer_delete(c->revert);
    delete c;
  } else if (c->revert) {
    lv_event_cb_t go = c->confirmed;
    disarm(b);
    go(e);
  } else {
    lv_label_set_text(c->text, c->sure.c_str());
    c->fill = lv_obj_get_style_bg_color(b, LV_PART_MAIN);
    lv_obj_set_style_bg_color(b, hex(pal->accent), 0);
    lv_obj_set_style_text_color(c->text, hex(0xFFFFFF), 0);
    c->revert = lv_timer_create(onRevert, 3000, b);
  }
}

int textWidth(const char* s, const lv_font_t* font) {
  int width = 0;
  for (const uint8_t* p = (const uint8_t*)s; *p;) {
    int more = *p < 0x80 ? 0 : *p < 0xE0 ? 1 : *p < 0xF0 ? 2 : 3;
    uint32_t letter = more ? *p & (0x3F >> more) : *p;
    for (p++; more-- && *p; p++) letter = (letter << 6) | (*p & 0x3F);
    if (letter == '\n') break;
    width += lv_font_get_glyph_width(font, letter, 0);
  }
  return width;
}

void bottomTabs(lv_obj_t* screen, const char* const* names, int count, int selected, lv_event_cb_t tapped) {
  lv_obj_t* bar = box(screen, MARGIN, BOTTOM - 32, 304, 32, pal->card, 16);
  // Each tab is as wide as its word, with the spare room shared out evenly around them.
  const lv_font_t* font = &owlyFont16;
  int words = 0;
  for (int i = 0; i < count; i++) words += textWidth(names[i], font);
  if (words + count * 22 > 298) {
    font = &owlyFont14;
    words = 0;
    for (int i = 0; i < count; i++) words += textWidth(names[i], font);
  }
  int spare = 298 - words, x = 3;
  for (int i = 0; i < count; i++) {
    bool on = selected == i;
    int w = textWidth(names[i], font) + spare / count + (i < spare % count);
    lv_obj_t* b = button(bar, names[i], x, 2, w - 2, 28, on ? pal->text : pal->card, on ? pal->bg : pal->dim);
    lv_obj_set_style_text_font(lv_obj_get_child(b, 0), font, 0);
    lv_obj_set_ext_click_area(b, 6);
    pressable(b, tapped, i);
    x += w;
  }
}

lv_obj_t* confirmButton(lv_obj_t* parent, const String& s, const String& sure, int x, int y, int w, int h,
                        lv_event_cb_t confirmed, intptr_t data) {
  lv_obj_t* b = button(parent, s, x, y, w, h, pal->card, pal->accent);
  lv_obj_set_user_data(b, new Confirm{lv_obj_get_child(b, 0), s, sure, confirmed, nullptr, {}});
  lv_obj_add_event_cb(b, onConfirmEvent, LV_EVENT_DELETE, nullptr);
  pressable(b, onConfirmEvent, data);  // the confirmed handler reads it from the same event
  return b;
}

static void onEqualizer(lv_event_t* e) {
  lv_obj_t* o = (lv_obj_t*)lv_event_get_current_target(e);
  lv_timer_t* timer = (lv_timer_t*)lv_obj_get_user_data(o);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    if (timer) lv_timer_delete(timer);
    return;
  }
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  uint32_t colour = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  float w = lv_area_get_width(&a) / 4.0f, h = lv_area_get_height(&a), t = millis() / 1000.0f;
  for (int i = 0; i < 4; i++) {
    float level = timer ? 0.25f + 0.75f * fabsf(sinf(t * (3.1f + i * 1.3f) + i)) : 0.25f;
    float bar = max(3.0f, h * level);
    shape(lv_event_get_layer(e), a.x1 + w * i + w / 2, a.y1 + h - bar / 2, w * 0.62f, bar, colour, 2);
  }
}
static void onBeat(lv_timer_t* t) { lv_obj_invalidate((lv_obj_t*)lv_timer_get_user_data(t)); }

lv_obj_t* equalizer(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour, bool moving) {
  lv_obj_t* o = box(parent, x, y, w, h, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  if (moving) lv_obj_set_user_data(o, lv_timer_create(onBeat, saving() ? 250 : 80, o));
  lv_obj_add_event_cb(o, onEqualizer, LV_EVENT_DRAW_MAIN_END, (void*)(uintptr_t)colour);
  lv_obj_add_event_cb(o, onEqualizer, LV_EVENT_DELETE, (void*)(uintptr_t)colour);
  return o;
}

lv_obj_t* backBar(lv_obj_t* parent, const String& title, lv_event_cb_t back, int y) {
  lv_obj_t* disc = box(parent, 4, y, 28, 28, pal->card, LV_RADIUS_CIRCLE);
  lv_obj_center(label(disc, LV_SYMBOL_LEFT, &owlyFont16, pal->text, 0, 0));
  lv_obj_set_ext_click_area(disc, 12);
  pressable(disc, back);
  if (title.length()) label(parent, title, &owlyFont16, pal->text, 40, y + 5, 200);
  return disc;
}

// One reading pace for every line that is too long, with a rest at its start on each pass. The
// time is worked out here because the library's own "speed" never takes longer than ten seconds,
// which sends a long line racing past.
lv_obj_t* marquee(lv_obj_t* l) {
  const int PIXELS_PER_SECOND = 24, REST_MS = 2000;
  static lv_anim_t rest;
  static bool ready = false;
  if (!ready) {
    lv_anim_init(&rest);
    lv_anim_set_delay(&rest, REST_MS);
    lv_anim_set_repeat_delay(&rest, REST_MS);
    lv_anim_set_repeat_count(&rest, LV_ANIM_REPEAT_INFINITE);
    ready = true;
  }
  lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
  const lv_font_t* font = lv_obj_get_style_text_font(l, LV_PART_MAIN);
  int travel = textWidth(lv_label_get_text(l), font) + 3 * lv_font_get_glyph_width(font, ' ', ' ');
  lv_obj_set_style_anim(l, &rest, 0);
  lv_obj_set_style_anim_duration(l, travel * 1000 / PIXELS_PER_SECOND, 0);
  return l;
}

static void onTapFeedback(lv_event_t*) { fxTap(); }

static void pressStyle(lv_obj_t* o) {
  lv_obj_set_clickable(o, true);
  lv_obj_set_gesture_bubble(o, true);
  lv_obj_set_style_opa(o, LV_OPA_60, LV_STATE_PRESSED);
}

// As on a phone, a finger that travels is swiping and presses nothing. The library only sees
// to that when something scrolls: on a short screen it would press whatever the swipe began on.
static lv_point_t pressedAt;
static void onPressedAt(lv_event_t*) {
  if (lv_indev_active()) lv_indev_get_point(lv_indev_active(), &pressedAt);
}
static void onlyIfStill(lv_event_t* e) {
  if (!lv_indev_active()) return;  // sent by the program, not by a finger
  lv_point_t now;
  lv_indev_get_point(lv_indev_active(), &now);
  if (LV_ABS(now.x - pressedAt.x) > 20 || LV_ABS(now.y - pressedAt.y) > 20) lv_event_stop_processing(e);
}

void pressable(lv_obj_t* o, lv_event_cb_t clicked, intptr_t data) {
  pressStyle(o);
  lv_obj_add_event_cb(o, onPressedAt, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(o, onlyIfStill, LV_EVENT_SHORT_CLICKED, nullptr);
  lv_obj_add_event_cb(o, onTapFeedback, LV_EVENT_SHORT_CLICKED, nullptr);
  lv_obj_add_event_cb(o, clicked, LV_EVENT_SHORT_CLICKED, (void*)data);
}

void holdable(lv_obj_t* o, lv_event_cb_t held, intptr_t data) {
  pressStyle(o);
  lv_obj_add_event_cb(o, onTapFeedback, LV_EVENT_LONG_PRESSED, nullptr);
  lv_obj_add_event_cb(o, held, LV_EVENT_LONG_PRESSED, (void*)data);
}

lv_obj_t* button(lv_obj_t* parent, const String& s, int x, int y, int w, int h, uint32_t fill, uint32_t ink) {
  lv_obj_t* b = box(parent, x, y, w, h, fill, h / 2);
  if (paperTheme()) {
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, hex(pal->text), 0);
  }
  lv_obj_center(label(b, s, &owlyFont16, ink, 0, 0));
  return b;
}

void signalBars(lv_obj_t* parent, int x, int y, int rssi) {
  int lit = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
  for (int i = 0; i < 4; i++)
    box(parent, x + i * 5, y + 8 - i * 2, 3, 3 + i * 2, i < lit ? pal->accent : pal->raised, 1);
}

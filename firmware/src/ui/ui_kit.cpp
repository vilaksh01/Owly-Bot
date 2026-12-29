// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/ui_kit.h"
#include "ui/emoji.h"
#include "core/lang.h"

#include <M5Unified.h>
#include <time.h>

#include "hal/fx.h"
#include "core/settings.h"
#include "core/pet_rules.h"
#include "core/state.h"
#include "ui/fonts.h"

// A theme is an accent plus, for each appearance it supports, the surfaces behind it.
struct Surfaces {
  uint32_t bg, card, raised, text, dim, hero, heroInk;
};
struct Theme {
  const char* name;
  uint32_t accent;
  Surfaces dark, light;
  uint8_t only;  // 0 follows Appearance, 1 always dark, 2 always light
};
static const Surfaces NIGHT_ = {0x000000, 0x1B1B1F, 0x2E2E34, 0xFFFFFF, 0x9C9CA6, 0xFFFFFF, 0x111114};
static const Surfaces DAY_ = {0xECECF0, 0xFFFFFF, 0xDCDCE3, 0x111114, 0x62626C, 0xFFFFFF, 0x111114};
static const Theme THEMES[] = {
    {"Signal", 0xF0342B, NIGHT_, DAY_, 0},
    {"Tangerine", 0xFF7A1A, NIGHT_, DAY_, 0},
    {"Ocean", 0x1E8BFF, NIGHT_, DAY_, 0},
    {"Violet", 0x8B5CF6, NIGHT_, DAY_, 0},
    {"Cyberpunk", 0xFF2A90,
     {0x07050F, 0x18122C, 0x2C2152, 0xF2EEFF, 0x8F86C8, 0x140F28, 0x35F2F7}, {}, 1},
    {"Retro", 0xC4501A, {},
     {0xEADBB8, 0xF7EDD3, 0xDCC89C, 0x2E2216, 0x7A684C, 0xFFF7E2, 0x2E2216}, 2},
    {"Terminal", 0x2BE35A,
     {0x000500, 0x06190B, 0x0F3317, 0xC9FFD4, 0x5FA873, 0x041407, 0xC9FFD4}, {}, 1},
    {"E-paper", 0x1A1917, {},
     {0xECEAE2, 0xDFDCD2, 0xCCC9BF, 0x141311, 0x4A4842, 0xF6F4EE, 0x141311}, 2},
    // After these, the saved choice is a place in this list: only add at the end.
    {"Forest", 0x4CC38A,
     {0x060D09, 0x101B15, 0x1E2F25, 0xE8F3EC, 0x86A08F, 0x0E2217, 0xBFEBD3}, {}, 1},
    {"Sunset", 0xFF7A59,
     {0x140B10, 0x24141B, 0x3A222B, 0xFFEFE6, 0xC59A94, 0x2A1620, 0xFFB38A}, {}, 1},
    {"Sakura", 0xE0457B, {},
     {0xFBEFF1, 0xFFFFFF, 0xF3D9DE, 0x2B1B20, 0x8A6A72, 0xFFFFFF, 0x2B1B20}, 2},
};
static const char* const PAPER_THEME = "E-paper";

int themeCount() { return sizeof(THEMES) / sizeof(*THEMES); }
bool themeIsPaper(int i) { return !strcmp(THEMES[i % themeCount()].name, PAPER_THEME); }
bool paperTheme() { return themeIsPaper(cfg.skin); }
bool themeFixed() { return THEMES[cfg.skin % themeCount()].only; }

// Sixteen shades from ink to paper, as on a real panel.
static void shades(uint16_t (&table)[16]) {
  for (int i = 0; i < 16; i++) {
    int r = 0x17 + (0xEC - 0x17) * i / 15, g = 0x16 + (0xEA - 0x16) * i / 15, b = 0x14 + (0xE2 - 0x14) * i / 15;
    table[i] = __builtin_bswap16((uint16_t)((r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)));
  }
}

void paperPixels(uint16_t* pixels, int x, int y, int w, int h, bool negative) {
  static uint16_t table[16];
  static bool made = false;
  if (!made) shades(table), made = true;
  for (int row = 0; row < h; row++) {
    uint16_t* p = pixels + row * w;
    uint32_t across = (y + row) * 2654435761u;  // the grain stays where it is on the panel
    for (int i = 0; i < w; i++) {
      uint32_t v = __builtin_bswap16(p[i]);
      int light = ((v >> 11) * 2 * 77 + (v >> 5 & 63) * 150 + (v & 31) * 2 * 29) >> 8;  // 0..63
      if (negative) light = 63 - light;
      uint32_t speck = (across + (x + i) * 40503u) * 2246822519u >> 29;  // 0..7
      int level = (light + 1) >> 2;
      if (level >= 15) level = speck == 0 ? 14 : 15;  // the fibre of the paper
      p[i] = table[level];
    }
  }
}

uint32_t paperColour(uint32_t rgb, bool negative) {
  int light = ((rgb >> 16 & 255) * 77 + (rgb >> 8 & 255) * 150 + (rgb & 255) * 29) >> 8;
  if (negative) light = 255 - light;
  return (uint32_t)(0x17 + (0xEC - 0x17) * light / 255) << 16 | (uint32_t)(0x16 + (0xEA - 0x16) * light / 255) << 8 |
         (uint32_t)(0x14 + (0xE2 - 0x14) * light / 255);
}
const char* themeName(int i) { return THEMES[i % themeCount()].name; }
uint32_t themeAccent(int i) { return THEMES[i % themeCount()].accent; }

uint32_t SIGNAL = 0xF0342B, HERO = 0xFFFFFF, HERO_INK = 0x111114;
static Palette current = {0x000000, 0x1B1B1F, 0x2E2E34, 0xFFFFFF, 0x9C9CA6, 0xF0342B, 0xFFFFFF, 0xFFFFFF, 0xF0342B};
const Palette* pal = &current;
static bool isDark = true;

lv_color_t hex(uint32_t c) { return lv_color_hex(c); }
bool darkTheme() { return isDark; }

static bool wantsDark() {
  if (cfg.theme == 1) return true;
  if (cfg.theme == 2) return false;
  if (!st.clockSet) return true;
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return t.tm_hour < 7 || t.tm_hour >= 19;
}

static bool dark(const Theme& theme) { return theme.only == 1 || (theme.only == 0 && wantsDark()); }
bool themeStale() {
  const Theme& theme = THEMES[cfg.skin % themeCount()];
  return dark(theme) != isDark || theme.accent != SIGNAL;
}

void applyTheme() {
  const Theme& theme = THEMES[cfg.skin % themeCount()];
  isDark = dark(theme);
  const Surfaces& s = isDark ? theme.dark : theme.light;
  SIGNAL = theme.accent;
  HERO = s.hero;
  HERO_INK = s.heroInk;
  //        ok: fine or finished   info: working    warn: waiting on you
  current = {s.bg, s.card, s.raised, s.text, s.dim, theme.accent, s.text, s.text, theme.accent};
  lv_display_t* d = lv_display_get_default();
  lv_display_set_theme(d, lv_theme_default_init(d, hex(pal->accent), hex(pal->accent), isDark, &owlyFont14));
}

// ---------------------------------------------------------------- widgets
const char* amPm(int hour) { return !cfg.hour12 ? "" : hour < 12 ? "AM" : "PM"; }

String timeDigits(int hour, int minute) {
  char s[8];
  if (cfg.hour12) snprintf(s, sizeof(s), "%d:%02d", hour % 12 ? hour % 12 : 12, minute);
  else snprintf(s, sizeof(s), "%02d:%02d", hour, minute);
  return s;
}

String timeOfDay(int hour, int minute) {
  String s = timeDigits(hour, minute);
  return cfg.hour12 ? s + " " + amPm(hour) : s;
}

String T(const char* english) { return tr(english, cfg.lang); }

lv_obj_t* box(lv_obj_t* parent, int x, int y, int w, int h, uint32_t colour, int radius) {
  lv_obj_t* o = lv_obj_create(parent);
  lv_obj_remove_style_all(o);
  lv_obj_set_pos(o, x, y);
  lv_obj_set_size(o, w, h);
  lv_obj_set_style_bg_color(o, hex(colour), 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(o, radius, 0);
  lv_obj_set_scrollable(o, false);
  lv_obj_set_clickable(o, false);
  return o;
}

lv_obj_t* label(lv_obj_t* parent, const String& s, const lv_font_t* font, uint32_t colour, int x, int y,
                int width) {
  lv_obj_t* l = lv_label_create(parent);
  const char* shown = tr(s.c_str(), cfg.lang);  // in the chosen language, when there are words for it
  lv_obj_set_style_text_font(l, hasEmoji(shown) ? withEmoji(font) : font, 0);
  lv_obj_set_style_text_color(l, hex(colour), 0);
  lv_obj_set_pos(l, x, y);
  if (width) {
    lv_obj_set_size(l, width, lv_font_get_line_height(font));
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
  }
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

// ---------------------------------------------------------------- lists and rows
lv_obj_t* makeList(lv_obj_t* screen, int top, int height) {
  lv_obj_t* list = box(screen, 0, top, 320, height, pal->bg, 0);
  lv_obj_set_scrollable(list, true);
  lv_obj_set_clickable(list, true);
  lv_obj_set_gesture_bubble(list, true);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
  lv_obj_set_style_pad_left(list, 8, 0);
  lv_obj_set_style_pad_row(list, 6, 0);
  lv_obj_set_style_pad_bottom(list, 8, 0);
  return list;
}

static void ruled(lv_obj_t* o) {
  if (!paperTheme()) return;
  lv_obj_set_style_border_width(o, 1, 0);
  lv_obj_set_style_border_color(o, hex(pal->text), 0);
}

lv_obj_t* card(lv_obj_t* list, int height) {
  lv_obj_t* c = box(list, 0, 0, 304, height, pal->card, 14);
  ruled(c);
  return c;
}

void section(lv_obj_t* list, const char* title) {
  lv_obj_t* head = box(list, 0, 0, 304, 18, pal->bg, 0);
  label(head, title, &owlyFont12, pal->dim, 6, 3);
}

typedef void (*Changed)();
typedef void (*Slid)(bool);

static void onToggle(lv_event_t* e) {
  bool* value = (bool*)lv_event_get_user_data(e);
  lv_obj_t* s = lv_event_get_target_obj(e);
  *value = lv_obj_has_state(s, LV_STATE_CHECKED);
  fxTap();
  if (Changed done = (Changed)lv_obj_get_user_data(s)) done();
}

void toggleRow(lv_obj_t* list, const char* title, bool* value, void (*changed)()) {
  lv_obj_t* c = card(list, 50);
  label(c, title, &owlyFont14, pal->text, 12, 16);
  lv_obj_t* s = lv_switch_create(c);
  lv_obj_set_size(s, 54, 30);
  lv_obj_set_pos(s, 238, 10);
  lv_obj_set_ext_click_area(s, 12);
  lv_obj_set_style_bg_color(s, hex(pal->accent), (uint32_t)LV_PART_INDICATOR | (uint32_t)LV_STATE_CHECKED);
  if (*value) lv_obj_add_state(s, LV_STATE_CHECKED);
  lv_obj_set_user_data(s, (void*)changed);
  lv_obj_add_event_cb(s, onToggle, LV_EVENT_VALUE_CHANGED, value);
}

static void onSlide(lv_event_t* e) {
  uint8_t* value = (uint8_t*)lv_event_get_user_data(e);
  lv_obj_t* s = lv_event_get_target_obj(e);
  *value = lv_slider_get_value(s);
  if (Slid slid = (Slid)lv_obj_get_user_data(s)) slid(lv_event_get_code(e) == LV_EVENT_RELEASED);
}

void sliderRow(lv_obj_t* list, const char* title, uint8_t* value, int max, void (*changed)(bool)) {
  lv_obj_t* c = card(list, 58);
  label(c, title, &owlyFont14, pal->text, 12, 20);
  lv_obj_t* s = lv_slider_create(c);
  lv_obj_set_size(s, 158, 12);
  lv_obj_set_pos(s, 128, 23);
  lv_obj_set_ext_click_area(s, 18);
  lv_obj_set_gesture_bubble(s, false);  // dragging is not a swipe back
  lv_slider_set_range(s, 0, max);
  lv_slider_set_value(s, *value, LV_ANIM_OFF);
  lv_obj_set_user_data(s, (void*)changed);
  lv_obj_add_event_cb(s, onSlide, LV_EVENT_VALUE_CHANGED, value);
  lv_obj_add_event_cb(s, onSlide, LV_EVENT_RELEASED, value);
}

static void onSegment(lv_event_t* e) {
  uint8_t* value = (uint8_t*)lv_event_get_user_data(e);
  lv_obj_t* m = lv_event_get_target_obj(e);
  uint32_t i = lv_buttonmatrix_get_selected_button(m);
  if (i == LV_BUTTONMATRIX_BUTTON_NONE) return;
  *value = i;
  fxTap();
  if (Changed done = (Changed)lv_obj_get_user_data(m)) done();
}

// map is a list of names ending with "".
void segmentRow(lv_obj_t* list, const char* title, uint8_t* value, const char* const* map, void (*changed)()) {
  lv_obj_t* c = card(list, 76);
  label(c, title, &owlyFont14, pal->text, 12, 8);
  lv_obj_t* m = lv_buttonmatrix_create(c);
  lv_obj_set_size(m, 288, 42);
  lv_obj_set_pos(m, 8, 28);
  lv_obj_set_gesture_bubble(m, true);
  lv_obj_set_style_pad_all(m, 3, 0);
  lv_obj_set_style_pad_column(m, 4, 0);
  lv_obj_set_style_border_width(m, 0, 0);
  lv_obj_set_style_radius(m, 18, 0);
  lv_obj_set_style_bg_color(m, hex(pal->raised), 0);
  lv_obj_set_style_radius(m, 16, LV_PART_ITEMS);
  lv_obj_set_style_shadow_width(m, 0, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(m, hex(pal->raised), LV_PART_ITEMS);
  lv_obj_set_style_text_color(m, hex(pal->text), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(m, hex(pal->accent), (uint32_t)LV_PART_ITEMS | (uint32_t)LV_STATE_CHECKED);
  lv_obj_set_style_text_color(m, hex(PAPER), (uint32_t)LV_PART_ITEMS | (uint32_t)LV_STATE_CHECKED);
  if (cfg.lang) {  // the matrix keeps the list it is given, so it gets a translated copy of its own
    int n = 0;
    while (*map[n]) n++;
    const char** words = (const char**)lv_malloc((n + 1) * sizeof(char*));
    if (words) {
      for (int i = 0; i < n; i++) words[i] = tr(map[i], cfg.lang);
      words[n] = "";
      map = words;
      lv_obj_add_event_cb(m, [](lv_event_t* e) { lv_free(lv_event_get_user_data(e)); }, LV_EVENT_DELETE, words);
    }
  }
  lv_buttonmatrix_set_map(m, map);
  lv_buttonmatrix_set_button_ctrl_all(m, LV_BUTTONMATRIX_CTRL_CHECKABLE);
  lv_buttonmatrix_set_one_checked(m, true);
  lv_buttonmatrix_set_button_ctrl(m, *value, LV_BUTTONMATRIX_CTRL_CHECKED);
  lv_obj_set_user_data(m, (void*)changed);
  lv_obj_add_event_cb(m, onSegment, LV_EVENT_VALUE_CHANGED, value);
}

void infoRow(lv_obj_t* list, const char* key, const String& value) {
  lv_obj_t* c = card(list, 38);
  label(c, key, &owlyFont14, pal->text, 12, 10);
  lv_obj_t* v = label(c, value, &owlyFont12, pal->dim, 0, 0);
  lv_obj_align(v, LV_ALIGN_RIGHT_MID, -12, 0);
}

lv_obj_t* navRow(lv_obj_t* list, Icon icon, uint32_t colour, const String& title, const String& value,
                 lv_event_cb_t clicked, intptr_t data) {
  lv_obj_t* c = card(list, 48);
  iconTile(c, 8, 7, 34, colour, icon);
  label(c, title, &owlyFont16, pal->text, 52, value.length() ? 6 : 14, 222);
  if (value.length()) label(c, value, &owlyFont12, pal->dim, 52, 27, 222);
  label(c, LV_SYMBOL_RIGHT, &owlyFont14, pal->dim, 282, 16);
  pressable(c, clicked, data);
  return c;
}

// ---------------------------------------------------------------- drawing
void shape(lv_layer_t* layer, float x, float y, float w, float h, uint32_t colour, int radius) {
  lv_draw_rect_dsc_t d;
  lv_draw_rect_dsc_init(&d);
  d.bg_color = hex(colour);
  d.radius = radius;
  lv_area_t a;
  a.x1 = lroundf(x - w / 2);
  a.y1 = lroundf(y - h / 2);
  a.x2 = a.x1 + max(1L, lroundf(w)) - 1;
  a.y2 = a.y1 + max(1L, lroundf(h)) - 1;
  lv_draw_rect(layer, &d, &a);
}

void stroke(lv_layer_t* layer, float x1, float y1, float x2, float y2, int width, uint32_t colour) {
  lv_draw_line_dsc_t d;
  lv_draw_line_dsc_init(&d);
  d.color = hex(colour);
  d.width = width;
  d.round_start = d.round_end = 1;
  d.p1.x = x1;
  d.p1.y = y1;
  d.p2.x = x2;
  d.p2.y = y2;
  lv_draw_line(layer, &d);
}

void triangle(lv_layer_t* layer, float x1, float y1, float x2, float y2, float x3, float y3, uint32_t colour) {
  lv_draw_triangle_dsc_t d;
  lv_draw_triangle_dsc_init(&d);
  d.color = hex(colour);
  d.p[0].x = x1;
  d.p[0].y = y1;
  d.p[1].x = x2;
  d.p[1].y = y2;
  d.p[2].x = x3;
  d.p[2].y = y3;
  lv_draw_triangle(layer, &d);
}

static void bolt(lv_layer_t* layer, float x, float y, float k, uint32_t colour, uint32_t halo) {
  static const int8_t around[][2] = {{-2, 0}, {2, 0}, {0, -2}, {0, 2}, {0, 0}};
  for (auto& o : around) {
    float ox = x + o[0], oy = y + o[1];
    uint32_t c = o[0] || o[1] ? halo : colour;
    triangle(layer, ox + 3 * k, oy - 9 * k, ox - 6 * k, oy + 2 * k, ox + 1 * k, oy + 2 * k, c);
    triangle(layer, ox - 1 * k, oy - 2 * k, ox + 6 * k, oy - 2 * k, ox - 3 * k, oy + 9 * k, c);
  }
}

// Outline, level and, while the cable is in, a green bolt.
void drawBattery(lv_layer_t* layer, float x, float y, float w, float h, int level, bool plugged,
                 uint32_t behind) {
  bool big = h > 30;
  float edge = big ? 3 : 1, gap = big ? 5 : 2;
  uint32_t rim = plugged ? GO_GREEN : pal->dim;
  uint32_t fill = plugged ? (darkTheme() ? 0x17692A : 0x9BE3AC)
                  : level <= 20 ? pal->accent : saving() ? pal->warn : pal->text;
  float r = big ? 14 : 4;
  shape(layer, x + w / 2, y + h / 2, w, h, rim, r);
  shape(layer, x + w / 2, y + h / 2, w - 2 * edge, h - 2 * edge, behind, r - edge);
  float inner = (w - 2 * gap) * max(level, 6) / 100.0f;
  shape(layer, x + gap + inner / 2, y + h / 2, inner, h - 2 * gap, fill, r - gap);
  shape(layer, x + w + (big ? 5 : 2), y + h / 2, big ? 6 : 2, h * 0.4f, rim, big ? 3 : 1);
  if (plugged) bolt(layer, x + w / 2, y + h / 2, big ? 2.6f : 0.85f, GO_GREEN, behind);
}

// ---------------------------------------------------------------- dot-matrix type
// Classic 5x7 capitals and figures: five columns per glyph, bit 0 at the top.
static const uint8_t* glyph(char c) {
  static const uint8_t letters[26][5] = {
      {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
      {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
      {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
      {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
      {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
      {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
      {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
      {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
      {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43}};
  static const uint8_t figures[10][5] = {
      {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46},
      {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
      {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
      {0x06, 0x49, 0x49, 0x29, 0x1E}};
  static const uint8_t colon[5] = {0x00, 0x36, 0x36, 0x00, 0x00}, percent[5] = {0x23, 0x13, 0x08, 0x64, 0x62},
                       dash[5] = {0x08, 0x08, 0x08, 0x08, 0x08}, blank[5] = {};
  c = toupper(c);
  if (c >= 'A' && c <= 'Z') return letters[c - 'A'];
  if (c >= '0' && c <= '9') return figures[c - '0'];
  return c == ':' ? colon : c == '%' ? percent : c == '-' ? dash : blank;
}

uint8_t dotColumn(char c, int column) { return column >= 0 && column < 5 ? glyph(c)[column] : 0; }

float dotWidth(const String& text, float pitch) { return text.length() ? (text.length() * 6 - 1) * pitch : 0; }

void dotText(lv_layer_t* layer, const String& text, float x, float y, float pitch, uint32_t colour, bool solid) {
  float dot = solid ? pitch + 1 : max(2.0f, pitch * 0.82f);
  for (size_t i = 0; i < text.length(); i++) {
    const uint8_t* g = glyph(text[i]);
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++)
        if (g[cx] >> cy & 1)
          shape(layer, x + (i * 6 + cx) * pitch + pitch / 2, y + cy * pitch + pitch / 2, dot, dot, colour,
                solid ? 0 : LV_RADIUS_CIRCLE);
  }
}

// A headline is a hundred round dots, and each one drawn alone is a job for the renderer. So the
// words are stamped into one mask when they change, and that is drawn in a single pass.
struct DotLabel {
  String text;
  float pitch;
  uint32_t colour;
  lv_image_dsc_t mask = {};
  uint8_t* pixels = nullptr;
  size_t room = 0;
  ~DotLabel() {
    lv_image_cache_drop(&mask);
    free(pixels);
  }
};

static bool stampDots(DotLabel* d) {
  int w = ceilf(dotWidth(d->text, d->pitch)) + 2, h = ceilf(7 * d->pitch) + 2;
  if (w <= 2) return false;
  if ((size_t)(w * h) > d->room) {
    free(d->pixels);
    d->pixels = (uint8_t*)ps_malloc(w * h);
    d->room = d->pixels ? w * h : 0;
  }
  if (!d->pixels) return false;
  memset(d->pixels, 0, w * h);
  // One dot, smoothed at its edge, copied wherever the letters have one.
  float size = max(2.0f, d->pitch * 0.82f), radius = size / 2;
  for (size_t i = 0; i < d->text.length(); i++)
    for (int cx = 0; cx < 5; cx++)
      for (int cy = 0; cy < 7; cy++) {
        if (!(dotColumn(d->text[i], cx) >> cy & 1)) continue;
        float x = (i * 6 + cx) * d->pitch + d->pitch / 2, y = cy * d->pitch + d->pitch / 2;
        for (int py = max(0, (int)(y - radius - 1)); py <= min(h - 1, (int)(y + radius + 1)); py++)
          for (int px = max(0, (int)(x - radius - 1)); px <= min(w - 1, (int)(x + radius + 1)); px++) {
            float inside = radius + 0.5f - hypotf(px + 0.5f - x, py + 0.5f - y);
            uint8_t cover = inside >= 1 ? 255 : inside <= 0 ? 0 : (uint8_t)(inside * 255);
            if (cover > d->pixels[py * w + px]) d->pixels[py * w + px] = cover;
          }
      }
  lv_image_cache_drop(&d->mask);
  d->mask.header.magic = LV_IMAGE_HEADER_MAGIC;
  d->mask.header.cf = LV_COLOR_FORMAT_A8;
  d->mask.header.w = w;
  d->mask.header.h = h;
  d->mask.header.stride = w;
  d->mask.data_size = w * h;
  d->mask.data = d->pixels;
  return true;
}

static void onDotEvent(lv_event_t* e) {
  DotLabel* d = (DotLabel*)lv_event_get_user_data(e);
  if (lv_event_get_code(e) == LV_EVENT_DELETE) {
    delete d;
    return;
  }
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  if (!d->pixels && !stampDots(d)) return;
  lv_draw_image_dsc_t picture;
  lv_draw_image_dsc_init(&picture);
  picture.src = &d->mask;
  picture.recolor = hex(d->colour);
  picture.recolor_opa = LV_OPA_COVER;
  lv_area_t at = {a.x1, a.y1, a.x1 + (int32_t)d->mask.header.w - 1, a.y1 + (int32_t)d->mask.header.h - 1};
  lv_draw_image(lv_event_get_layer(e), &picture, &at);
}

lv_obj_t* dotLabel(lv_obj_t* parent, const String& text, int x, int y, float pitch, uint32_t colour) {
  lv_obj_t* o = box(parent, x, y, ceilf(dotWidth(text, pitch)) + 2, ceilf(7 * pitch) + 2, 0, 0);
  lv_obj_set_style_bg_opa(o, LV_OPA_TRANSP, 0);
  DotLabel* d = new DotLabel;
  d->text = text;
  d->pitch = pitch;
  d->colour = colour;
  lv_obj_add_event_cb(o, onDotEvent, LV_EVENT_DRAW_MAIN_END, d);
  lv_obj_add_event_cb(o, onDotEvent, LV_EVENT_DELETE, d);
  lv_obj_set_user_data(o, d);
  return o;
}

void dotSet(lv_obj_t* o, const String& text) {
  DotLabel* d = (DotLabel*)lv_obj_get_user_data(o);
  if (d->text == text) return;
  d->text = text;
  free(d->pixels);  // stamped again when it is next drawn
  d->pixels = nullptr;
  d->room = 0;
  lv_obj_invalidate(o);
}

// ---------------------------------------------------------------- icons
// Drawn on a 32 x 32 grid around (cx, cy); k scales it. `cut` is the colour behind, for holes.
void drawIcon(lv_layer_t* l, Icon icon, float cx, float cy, float k, uint32_t ink, uint32_t cut) {
  auto box_ = [&](float x, float y, float w, float h, float r, uint32_t c) {
    shape(l, cx + x * k, cy + y * k, w * k, h * k, c, r >= 99 ? LV_RADIUS_CIRCLE : lroundf(r * k));
  };
  auto line = [&](float x1, float y1, float x2, float y2, float w, uint32_t c) {
    stroke(l, cx + x1 * k, cy + y1 * k, cx + x2 * k, cy + y2 * k, max(1L, lroundf(w * k)), c);
  };
  auto tri = [&](float x1, float y1, float x2, float y2, float x3, float y3, uint32_t c) {
    triangle(l, cx + x1 * k, cy + y1 * k, cx + x2 * k, cy + y2 * k, cx + x3 * k, cy + y3 * k, c);
  };
  switch (icon) {
    case Icon::Inbox:
      box_(0, 1, 24, 17, 4, ink);
      line(-10, -5, 0, 3, 2.4f, cut);
      line(10, -5, 0, 3, 2.4f, cut);
      break;
    case Icon::Agents:  // a spark
      tri(0, -13, -3.5f, -3.5f, 3.5f, -3.5f, ink);
      tri(0, 13, -3.5f, 3.5f, 3.5f, 3.5f, ink);
      tri(-13, 0, -3.5f, -3.5f, -3.5f, 3.5f, ink);
      tri(13, 0, 3.5f, -3.5f, 3.5f, 3.5f, ink);
      box_(0, 0, 8, 8, 0, ink);
      box_(9, -9, 4, 4, 99, ink);
      break;
    case Icon::Remote:  // previous, play, next
      tri(-5, -9, -5, 9, 8, 0, ink);
      box_(11, 0, 3, 18, 1.5f, ink);
      box_(-11, 0, 3, 18, 1.5f, ink);
      break;
    case Icon::Mic:
      box_(0, -5, 10, 17, 99, ink);
      line(-9, -2, -8, 3, 2.4f, ink);
      line(9, -2, 8, 3, 2.4f, ink);
      line(-8, 3, 0, 8, 2.4f, ink);
      line(8, 3, 0, 8, 2.4f, ink);
      line(0, 8, 0, 12, 2.4f, ink);
      line(-5, 12, 5, 12, 2.4f, ink);
      break;
    case Icon::Folder:
      box_(-5, -7, 12, 6, 2, ink);
      box_(0, 2, 24, 17, 4, ink);
      line(-9, -2, 9, -2, 1.6f, cut);
      break;
    case Icon::Play:  // game pad
      box_(0, 1, 28, 17, 8, ink);
      box_(-7, 0, 9, 3, 1, cut);
      box_(-7, 0, 3, 9, 1, cut);
      box_(6, -2, 4, 4, 99, cut);
      box_(10, 3, 4, 4, 99, cut);
      break;
    case Icon::Owl:
      tri(-12, -4, -11, -14, -3, -9, ink);
      tri(12, -4, 11, -14, 3, -9, ink);
      box_(0, 1, 24, 24, 11, ink);
      box_(-5.5f, -2, 9, 9, 99, cut);
      box_(5.5f, -2, 9, 9, 99, cut);
      box_(-5.5f, -2, 3.5f, 3.5f, 99, ink);
      box_(5.5f, -2, 3.5f, 3.5f, 99, ink);
      tri(-2.5f, 3, 2.5f, 3, 0, 7.5f, cut);
      break;
    case Icon::Settings:
      for (int i = 0; i < 8; i++) {
        float a = i * PI / 4;
        line(cosf(a) * 7, sinf(a) * 7, cosf(a) * 11.5f, sinf(a) * 11.5f, 5, ink);
      }
      box_(0, 0, 18, 18, 99, ink);
      box_(0, 0, 7, 7, 99, cut);
      break;
    case Icon::Apps:
      for (int x = -1; x <= 1; x += 2)
        for (int y = -1; y <= 1; y += 2) box_(x * 6, y * 6, 9, 9, 3, ink);
      break;
    case Icon::Sun:
      box_(0, 0, 11, 11, 99, ink);
      for (int i = 0; i < 8; i++) {
        float a = i * PI / 4;
        line(cosf(a) * 9, sinf(a) * 9, cosf(a) * 12, sinf(a) * 12, 2.6f, ink);
      }
      break;
    case Icon::Speaker:
      box_(-8, 0, 6, 10, 1, ink);
      tri(-7, -4, 2, -11, 2, 11, ink);
      tri(-7, -4, -7, 4, 2, 11, ink);
      line(7, -5, 7, 5, 2.4f, ink);
      line(11, -8, 11, 8, 2.4f, ink);
      break;
    case Icon::Bell:
      box_(0, -2, 17, 18, 8, ink);
      box_(0, 6, 22, 5, 2, ink);
      box_(0, 11, 7, 5, 99, ink);
      box_(0, -12, 4, 4, 99, ink);
      break;
    case Icon::Battery:
      box_(-1, 0, 24, 14, 4, ink);
      box_(-1, 0, 19, 9, 2, cut);
      box_(-4, 0, 11, 5, 1, ink);
      box_(13, 0, 3, 6, 1, ink);
      break;
    case Icon::Card:  // memory card
      box_(1, 2, 18, 22, 3, ink);
      tri(-8, -9, -2, -12, -2, -5, ink);
      for (int i = 0; i < 3; i++) box_(-3 + i * 5, -5, 2.4f, 6, 1, cut);
      break;
    case Icon::Info:
      box_(0, 0, 24, 24, 99, ink);
      box_(0, -6, 4, 4, 99, cut);
      box_(0, 3, 4, 11, 2, cut);
      break;
    case Icon::Bluetooth:
      line(0, -12, 0, 12, 2.6f, ink);
      line(0, -12, 7, -6, 2.6f, ink);
      line(7, -6, -7, 6, 2.6f, ink);
      line(-7, -6, 7, 6, 2.6f, ink);
      line(7, 6, 0, 12, 2.6f, ink);
      break;
    case Icon::Check:
      box_(0, 0, 24, 24, 7, ink);
      line(-6, 0, -2, 5, 3.4f, cut);
      line(-2, 5, 7, -5, 3.4f, cut);
      break;
    case Icon::Wallet:
      box_(0, 1, 26, 20, 5, ink);
      line(-9, -12, 7, -12, 3, ink);  // a note standing out of it
      box_(7, 2, 12, 9, 3, cut);
      box_(6, 2, 4, 4, 99, ink);
      break;
    case Icon::Text:
      box_(0, 0, 20, 24, 3, ink);
      for (int i = 0; i < 4; i++) line(-6, -6 + i * 4.5f, i == 3 ? 1 : 6, -6 + i * 4.5f, 2, cut);
      break;
    case Icon::Calc:
      box_(0, 0, 22, 26, 5, ink);
      box_(0, -7, 16, 6, 2, cut);
      for (int x = 0; x < 3; x++)
        for (int y = 0; y < 2; y++) box_(-5.5f + x * 5.5f, 2 + y * 6, 3.6f, 3.6f, 99, cut);
      break;
    case Icon::Torch:
      box_(0, -7, 18, 8, 2, ink);
      box_(0, 5, 10, 18, 3, ink);
      box_(0, 2, 3.4f, 6, 2, cut);
      break;
    case Icon::Camera:
      box_(0, 2, 24, 16, 4, ink);
      box_(-5, -7, 8, 5, 2, ink);
      box_(0, 2, 10, 10, 99, cut);
      box_(0, 2, 5, 5, 99, ink);
      break;
    case Icon::Cloud:
    case Icon::Partly:
    case Icon::Fog:
    case Icon::Rain:
    case Icon::Snow:
    case Icon::Storm: {
      float up = icon == Icon::Rain || icon == Icon::Snow || icon == Icon::Storm || icon == Icon::Fog ? -4.0f : 1.0f;
      if (icon == Icon::Partly) {  // the sun behind it, to the upper left
        box_(-5, -6, 9, 9, 99, ink);
        for (int i = 0; i < 5; i++) {
          float a = PI * (0.75f + i * 0.25f);
          line(-5 + cosf(a) * 7, -6 + sinf(a) * 7, -5 + cosf(a) * 10, -6 + sinf(a) * 10, 2.0f, ink);
        }
        box_(3, 4, 16, 9, 4.5f, cut);  // a rim of the background around the cloud
      }
      float x = icon == Icon::Partly ? 3.0f : 0.0f, y = icon == Icon::Partly ? 3.0f : up;
      float s = icon == Icon::Partly ? 0.72f : 1.0f;
      box_(x - 5.5f * s, y + 2 * s, 9 * s, 9 * s, 99, ink);
      box_(x, y - 2 * s, 12 * s, 12 * s, 99, ink);
      box_(x + 6 * s, y + 2 * s, 9 * s, 9 * s, 99, ink);
      box_(x + 0.5f * s, y + 4 * s, 18 * s, 7 * s, 3.5f * s, ink);
      if (icon == Icon::Rain) {
        for (int i = -1; i <= 1; i++) line(i * 6 - 1, 8, i * 6 - 3, 13, 2.2f, ink);
      } else if (icon == Icon::Snow) {
        for (int i = -1; i <= 1; i++) box_(i * 6, 11, 3.4f, 3.4f, 99, ink);
      } else if (icon == Icon::Storm) {
        tri(1.5f, 6, -3, 12, 1, 12, ink);
        tri(-1, 10, 4, 10, -1.5f, 17, ink);
      } else if (icon == Icon::Fog) {
        line(-9, 9, 9, 9, 2.2f, ink);
        line(-6, 13, 12, 13, 2.2f, ink);
      }
      break;
    }
    case Icon::Globe:
      box_(0, 0, 24, 24, 99, ink);
      box_(0, 0, 14, 24, 99, cut);  // a meridian: the ring that is left is its line
      box_(0, 0, 11.6f, 24, 99, ink);
      line(-12, 0, 12, 0, 1.8f, cut);
      line(-10, -6.5f, 10, -6.5f, 1.6f, cut);
      line(-10, 6.5f, 10, 6.5f, 1.6f, cut);
      line(0, -12, 0, 12, 1.8f, cut);
      break;
    case Icon::Qr:  // the plain owl stamp: the Cards app
    case Icon::StampTie:
    case Icon::StampGlobe:
    case Icon::StampMail:
    case Icon::StampNote:
    case Icon::StampCoin:
    case Icon::StampMusic: {
      box_(0, 0, 26, 26, 4, ink);  // the stamp, with its edge worn into small notches
      for (int i = -3; i <= 3; i++) {
        float p = i * 3.5f;
        box_(p, -13, 2, 2, 99, cut), box_(p, 13, 2, 2, 99, cut), box_(-13, p, 2, 2, 99, cut), box_(13, p, 2, 2, 99, cut);
      }
      box_(0, 0, 21, 21, 3, cut);
      tri(-8.6f, -9, -4.2f, -8.2f, -8.6f, -4.6f, ink);  // ear tufts
      tri(8.6f, -9, 4.2f, -8.2f, 8.6f, -4.6f, ink);
      for (int side = -1; side <= 1; side += 2) {  // eyes: a ring and a pupil
        box_(side * 4.4f, -3.2f, 8, 8, 99, ink);
        box_(side * 4.4f, -3.2f, 4.2f, 4.2f, 99, cut);
        box_(side * 4.4f, -3.2f, 2, 2, 99, ink);
      }
      tri(-1.4f, 0.4f, 1.4f, 0.4f, 0, 3.2f, ink);  // beak
      switch (icon) {
        case Icon::StampTie:
          tri(-3.6f, 5, -3.6f, 8.6f, -0.5f, 6.8f, ink);
          tri(3.6f, 5, 3.6f, 8.6f, 0.5f, 6.8f, ink);
          box_(0, 6.8f, 1.8f, 1.8f, 0.5f, ink);
          break;
        case Icon::StampGlobe:
          box_(0, 6.8f, 6, 6, 99, ink);
          box_(0, 6.8f, 3.8f, 3.8f, 99, cut);
          line(-3, 6.8f, 3, 6.8f, 0.8f, ink);
          break;
        case Icon::StampMail:
          box_(0, 6.8f, 8, 5, 0.8f, ink);
          line(-3.4f, 5.3f, 0, 7.4f, 0.9f, cut);
          line(3.4f, 5.3f, 0, 7.4f, 0.9f, cut);
          break;
        case Icon::StampNote:
          line(-3.4f, 5, 3.4f, 5, 1, ink);
          line(-3.4f, 6.8f, 3.4f, 6.8f, 1, ink);
          line(-3.4f, 8.6f, 1, 8.6f, 1, ink);
          break;
        case Icon::StampCoin:
          box_(0, 6.8f, 6.6f, 6.6f, 99, ink);
          box_(0, 6.8f, 3.6f, 3.6f, 99, cut);
          box_(0, 6.8f, 1.4f, 1.4f, 99, ink);
          break;
        case Icon::StampMusic:
          box_(-1.6f, 8, 3.4f, 3, 99, ink);
          line(-0.2f, 8, -0.2f, 4.2f, 1, ink);
          line(-0.2f, 4.2f, 2.8f, 5.4f, 1, ink);
          break;
        default: break;  // the plain stamp
      }
      break;
    }
    case Icon::Chat:
      box_(0, -1, 26, 18, 7, ink);
      tri(-8, 6, -1, 6, -9, 13, ink);
      for (int i = -1; i <= 1; i++) box_(i * 6.5f, -1, 3.2f, 3.2f, 99, cut);
      break;
    case Icon::Moon:
      for (float y = -12; y < 12; y += 1.0f / k) {
        float mid = y + 0.5f / k, half = sqrtf(max(0.0f, 144 - mid * mid));
        float bite = 100 - (mid + 5) * (mid + 5);  // the circle that takes the top right away
        float right = bite > 0 ? min(half, 6 - sqrtf(bite)) : half;
        if (right > -half) box_((right - half) / 2, mid, right + half, 1.3f / k, 0, ink);
      }
      break;
    case Icon::Dice:
      box_(0, 0, 24, 24, 6, ink);
      for (int i = -1; i <= 1; i++) box_(i * 6, i * 6, 4.5f, 4.5f, 99, cut);
      break;
    case Icon::Ball:
      box_(0, 0, 24, 24, 99, ink);
      box_(-4.5f, -4.5f, 7, 7, 99, cut);
      break;
    case Icon::Pencil:
      line(-6, 6, 8, -8, 7, ink);
      tri(-12, 12, -9, 3, -3, 9, ink);
      line(2.5f, -8, 8, -2.5f, 1.8f, cut);
      break;
    case Icon::Palette:  // a painter's, with its thumb hole
      box_(0, 0, 28, 24, 12, ink);
      box_(-7, -1, 4.5f, 4.5f, 99, cut);
      box_(-1, -6, 4.5f, 4.5f, 99, cut);
      box_(6, -3, 4.5f, 4.5f, 99, cut);
      box_(4, 6, 7, 6, 99, cut);
      break;
    case Icon::Heart:
      box_(-5.5f, -3, 13, 13, 99, ink);
      box_(5.5f, -3, 13, 13, 99, ink);
      tri(-11.6f, -0.5f, 11.6f, -0.5f, 0, 12, ink);
      break;
    case Icon::Star:
      for (int i = 0; i < 5; i++) {
        float a = i * 2 * PI / 5 - PI / 2, side = PI / 5, inner = 5.6f;
        float tx = cosf(a) * 13, ty = sinf(a) * 13;
        float lx = cosf(a - side) * inner, ly = sinf(a - side) * inner;
        float rx = cosf(a + side) * inner, ry = sinf(a + side) * inner;
        // each point reaches into the middle, so no seam shows where they meet it
        tri(tx, ty, tx + (lx - tx) * 1.25f, ty + (ly - ty) * 1.25f, tx + (rx - tx) * 1.25f,
            ty + (ry - ty) * 1.25f, ink);
      }
      box_(0, 0, 10, 10, 99, ink);
      break;
    case Icon::Timer:
      box_(0, 2, 24, 24, 99, ink);
      box_(0, 2, 17, 17, 99, cut);
      line(0, 2, 0, -4, 3, ink);
      line(0, 2, 5, 4, 3, ink);
      box_(0, -13, 8, 3.5f, 1, ink);
      break;
    case Icon::Clock:
      box_(0, 0, 26, 26, 99, ink);
      box_(0, 0, 19, 19, 99, cut);
      line(0, 0, 0, -6, 3, ink);
      line(0, 0, 5, 0, 3, ink);
      break;
    case Icon::Code:
      line(-6, -7, -13, 0, 3.4f, ink);
      line(-13, 0, -6, 7, 3.4f, ink);
      line(6, -7, 13, 0, 3.4f, ink);
      line(13, 0, 6, 7, 3.4f, ink);
      line(3, -11, -3, 11, 3, ink);
      break;
    case Icon::Wifi:
      for (int ring = 0; ring < 3; ring++) {
        float r = 7 + ring * 6.5f;
        for (int a = -45; a < 45; a += 15)
          line(sinf(a * PI / 180) * r, 9 - cosf(a * PI / 180) * r, sinf((a + 15) * PI / 180) * r,
               9 - cosf((a + 15) * PI / 180) * r, 3.2f, ink);
      }
      box_(0, 9, 5, 5, 99, ink);
      break;
    case Icon::Wave: {
      static const uint8_t h[] = {8, 16, 24, 13, 19, 9};
      for (int i = 0; i < 6; i++) box_(-12.5f + i * 5, 0, 3, h[i], 1.5f, ink);
      break;
    }
  }
}

// The one red detail on a white app icon.
static void accent(lv_layer_t* l, Icon icon, float cx, float cy, float k) {
  auto dot = [&](float x, float y, float w, float h, float r) {
    shape(l, cx + x * k, cy + y * k, w * k, h * k, SIGNAL, r >= 99 ? LV_RADIUS_CIRCLE : lroundf(r * k));
  };
  switch (icon) {
    case Icon::Inbox: dot(10, -8, 9, 9, 99); break;
    case Icon::Agents: dot(9, -9, 5, 5, 99); break;
    case Icon::Remote: dot(11, 0, 3, 18, 1.5f); dot(-11, 0, 3, 18, 1.5f); break;
    case Icon::Mic: dot(0, -5, 10, 17, 99); break;
    case Icon::Folder: dot(-5, -7, 12, 5, 2); break;
    case Icon::Play: dot(6, -2, 4, 4, 99); dot(10, 3, 4, 4, 99); break;
    case Icon::Owl: dot(-5.5f, -2, 4, 4, 99); dot(5.5f, -2, 4, 4, 99); break;
    case Icon::Settings: dot(0, 0, 6, 6, 99); break;
    case Icon::Apps: dot(6, -6, 9, 9, 3); break;
    case Icon::Calc: dot(5.5f, 8, 3.8f, 3.8f, 99); break;
    case Icon::Timer: dot(0, -13, 8, 3.5f, 1); break;
    case Icon::Clock: dot(0, 0, 4.5f, 4.5f, 99); break;
    case Icon::Code: stroke(l, cx + 3 * k, cy - 11 * k, cx - 3 * k, cy + 11 * k, lroundf(3 * k), SIGNAL); break;
    case Icon::Wifi: dot(0, 9, 6, 6, 99); break;
    case Icon::Dice: dot(0, 0, 4.5f, 4.5f, 99); break;
    case Icon::Ball: dot(-4.5f, -4.5f, 7, 7, 99); break;
    case Icon::Pencil: dot(8, -8, 6, 6, 99); break;
    case Icon::Palette: dot(-1, -6, 4.5f, 4.5f, 99); break;
    default: break;
  }
}

static void drawTileIcon(lv_event_t* e) {
  lv_obj_t* o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  uint32_t bg = data & 0xFFFFFF;
  float cx = a.x1 + size / 2, cy = a.y1 + size / 2, k = size / 48.0f;
  Icon icon = (Icon)(data >> 24);
  bool app = bg == APP_DISC || bg == INK;
  drawIcon(lv_event_get_layer(e), icon, cx, cy, k, bg == APP_DISC ? INK : bg == SIGNAL || bg == INK ? PAPER : SIGNAL,
           bg);
  if (app) accent(lv_event_get_layer(e), icon, cx, cy, k);
}

static void drawColourIcon(lv_event_t* e) {
  lv_obj_t* o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  uint32_t bg = data & 0xFFFFFF;
  // How bright the eye finds the colour, 0..255: dark ink on light discs.
  int light = (((bg >> 16) & 255) * 30 + ((bg >> 8) & 255) * 59 + (bg & 255) * 11) / 100;
  drawIcon(lv_event_get_layer(e), (Icon)(data >> 24), a.x1 + size / 2, a.y1 + size / 2, size / 48.0f,
           light > 150 ? INK : PAPER, bg);
}

lv_obj_t* colourTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon) {
  lv_obj_t* t = box(parent, x, y, size, size, colour, LV_RADIUS_CIRCLE);
  lv_obj_add_event_cb(t, drawColourIcon, LV_EVENT_DRAW_MAIN_END,
                      (void*)(uintptr_t)((uint32_t)icon << 24 | colour));
  return t;
}

bool iconByName(const char* name, Icon& icon) {
  static const struct {
    const char* name;
    Icon icon;
  } NAMES[] = {
      {"dice", Icon::Dice},     {"ball", Icon::Ball},       {"pencil", Icon::Pencil},  {"heart", Icon::Heart},
      {"star", Icon::Star},     {"game", Icon::Play},       {"music", Icon::Remote},   {"mic", Icon::Mic},
      {"folder", Icon::Folder}, {"owl", Icon::Owl},         {"gear", Icon::Settings},  {"sun", Icon::Sun},
      {"moon", Icon::Moon},     {"bell", Icon::Bell},       {"torch", Icon::Torch},    {"timer", Icon::Timer},
      {"calc", Icon::Calc},     {"code", Icon::Code},       {"wifi", Icon::Wifi},      {"mail", Icon::Inbox},
      {"spark", Icon::Agents},  {"speaker", Icon::Speaker}, {"bluetooth", Icon::Bluetooth},
      {"palette", Icon::Palette},
  };
  for (const auto& entry : NAMES)
    if (strcasecmp(name, entry.name) == 0) {
      icon = entry.icon;
      return true;
    }
  return false;
}

lv_obj_t* iconTile(lv_obj_t* parent, int x, int y, int size, uint32_t colour, Icon icon) {
  lv_obj_t* t = box(parent, x, y, size, size, colour, LV_RADIUS_CIRCLE);
  lv_obj_add_event_cb(t, drawTileIcon, LV_EVENT_DRAW_MAIN_END,
                      (void*)(uintptr_t)((uint32_t)icon << 24 | colour));
  return t;
}

static void drawGlyph(lv_event_t* e) {
  lv_obj_t* o = lv_event_get_target_obj(e);
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  float size = a.x2 - a.x1 + 1;
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  drawIcon(lv_event_get_layer(e), (Icon)(data >> 24), a.x1 + size / 2, a.y1 + size / 2, size / 32.0f, data & 0xFFFFFF, pal->card);
}

lv_obj_t* glyph(lv_obj_t* parent, int x, int y, int size, uint32_t ink, Icon icon) {
  lv_obj_t* g = box(parent, x, y, size, size, pal->card, 0);
  lv_obj_set_style_bg_opa(g, LV_OPA_TRANSP, 0);
  lv_obj_set_clickable(g, false);  // the card under it takes the tap
  lv_obj_add_event_cb(g, drawGlyph, LV_EVENT_DRAW_MAIN_END, (void*)(uintptr_t)((uint32_t)icon << 24 | (ink & 0xFFFFFF)));
  return g;
}

lv_obj_t* appBadge(lv_obj_t* parent, int x, int y, int size, const String& app, bool urgent) {
  uint32_t fill = urgent ? SIGNAL : pal->text;
  if (app == "Agent") return colourTile(parent, x, y, size, fill, Icon::Agents);
  if (app == "Usage") return colourTile(parent, x, y, size, fill, Icon::Battery);
  if (app == "Bluetooth") return colourTile(parent, x, y, size, fill, Icon::Bluetooth);
  if (app == "Alarm" || app == "Timer") return colourTile(parent, x, y, size, fill, Icon::Clock);
  lv_obj_t* o = box(parent, x, y, size, size, fill, LV_RADIUS_CIRCLE);
  size_t n = 1;  // the first letter, whole
  while (n < app.length() && (app[n] & 0xC0) == 0x80) n++;
  String initial = app.substring(0, n);
  initial.toUpperCase();
  lv_obj_center(label(o, initial, size >= 32 ? &owlyFont20 : &owlyFont14, urgent ? PAPER : pal->bg, 0, 0));
  return o;
}

void signalBars(lv_obj_t* parent, int x, int y, int rssi) {
  int lit = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -78 ? 2 : 1;
  for (int i = 0; i < 4; i++)
    box(parent, x + i * 5, y + 8 - i * 2, 3, 3 + i * 2, i < lit ? pal->accent : pal->raised, 1);
}

// ---------------------------------------------------------------- the mascot
OwlPose idlePose() {
  uint32_t now = millis();
  OwlPose p;
  p.bob = sinf(now / 450.0f) * 1.8f;
  p.lookX = sinf(now / 1100.0f);
  p.open = (now % 3400) < 150 ? 0.12f : 1.0f;
  p.wear = cfg.wear;
  return p;
}

static bool inTriangle(float px, float py, float ax, float ay, float bx, float by, float cx, float cy) {
  float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by), d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy),
        d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
  return !((d1 < 0 || d2 < 0 || d3 < 0) && (d1 > 0 || d2 > 0 || d3 > 0));
}

// Replace the right half of the bird with round dots in the accent colour, the same
// texture as the dot-matrix headline.
static void dotHalf(lv_layer_t* layer, float x, float y, float k, uint32_t behind, float flap) {
  shape(layer, x + 17 * k, y - 2.5f * k, 34 * k, 62 * k, behind, 0);
  float step = max(4.0f, 4.7f * k), dot = step * 0.76f;
  for (float dx = step * 0.45f; dx < 32 * k; dx += step)
    for (float dy = -32 * k; dy < 29 * k; dy += step) {
      float u = dx / k, v = dy / k;
      float qx = max(fabsf(u) - 2.0f, 0.0f), qy = max(fabsf(v - 1) - 4.0f, 0.0f);
      float wx = (u - 24) / 6.5f, wy = (v - (9 - flap)) / 13.5f;
      bool body = qx * qx + qy * qy <= 23 * 23, wing = wx * wx + wy * wy <= 1,
           ear = inTriangle(u, v, 24, -12, 22, -32, 6, -22);
      float ex = u - 11.5f, ey = v + 7;
      if ((body || wing || ear) && ex * ex + ey * ey > 13.5f * 13.5f)
        shape(layer, x + dx, y + dy, dot, dot, SIGNAL);
    }
}

// What it has on, drawn around the head (ears reach 32 above the middle, the neck is at 16).
static void drawWear(lv_layer_t* layer, float x, float y, float k, int wear) {
  const uint32_t gold = 0xFFC531, pink = 0xFF7BB5, grey = 0x8B8B96;
  const uint32_t deep = SIGNAL >> 1 & 0x7F7F7F;  // the accent in shadow
  auto tri = [&](float ax, float ay, float bx, float by, float cx, float cy, uint32_t colour) {
    triangle(layer, x + ax * k, y + ay * k, x + bx * k, y + by * k, x + cx * k, y + cy * k, colour);
  };
  auto dot = [&](float dx, float dy, float w, float h, uint32_t colour, int r = LV_RADIUS_CIRCLE) {
    shape(layer, x + dx * k, y + dy * k, w * k, h * k, colour, r == LV_RADIUS_CIRCLE ? r : lroundf(r * k));
  };
  switch (wear) {
    case WEAR_CAP:  // crown of the cap, a band under it and the peak out to one side
      dot(0, -26, 30, 17, SIGNAL, 9), dot(0, -19, 32, 5, deep, 2), dot(19, -18, 17, 5, deep, 2),
          dot(0, -35, 6, 5, deep);
      break;
    case WEAR_BOW:  // a shaded edge keeps it clear of the dots behind
      tri(-16, 11, -16, 29, 2, 20, deep), tri(16, 11, 16, 29, -2, 20, deep);
      tri(-13, 14, -13, 26, 0, 20, SIGNAL), tri(13, 14, 13, 26, 0, 20, SIGNAL), dot(0, 20, 8, 9, deep);
      break;
    case WEAR_FLOWER:
      for (int i = 0; i < 5; i++) dot(19 + cosf(i * 1.256f) * 5, -24 + sinf(i * 1.256f) * 5, 8, 8, pink);
      dot(19, -24, 7, 7, gold);
      break;
    case WEAR_SCARF:
      dot(13, 27, 11, 18, SIGNAL, 3), dot(13, 33, 11, 3, deep, 0), dot(0, 18, 42, 11, SIGNAL, 5);
      dot(-11, 18, 5, 11, deep, 0), dot(1, 18, 5, 11, deep, 0);
      break;
    case WEAR_PARTY:
      tri(-12, -23, 12, -23, 2, -47, SIGNAL), dot(2, -47, 7, 7, PAPER), dot(0, -23, 26, 4, gold);
      break;
    case WEAR_PHONES: {
      for (int i = 0; i < 10; i++) {  // the band, as an arc over the head
        float a = 3.1416f + i * 0.31416f, b = a + 0.31416f;
        stroke(layer, x + cosf(a) * 26 * k, y + (-8 + sinf(a) * 24) * k, x + cosf(b) * 26 * k,
               y + (-8 + sinf(b) * 24) * k, max(2L, lroundf(4 * k)), grey);
      }
      dot(-26, -4, 11, 20, SIGNAL), dot(26, -4, 11, 20, SIGNAL), dot(-26, -4, 4, 12, deep), dot(26, -4, 4, 12, deep);
      break;
    }
    case WEAR_CROWN:
      tri(-13, -26, -13, -41, -4, -28, gold), tri(-7, -27, 0, -44, 7, -27, gold), tri(13, -26, 13, -41, 4, -28, gold);
      dot(0, -26, 28, 7, gold, 2);
      break;
    default: break;
  }
}

void drawOwl(lv_layer_t* layer, float cx, float cy, float k, const OwlPose& p) {
  float x = cx + p.lean * k, y = cy + (p.bob + 3) * k;
  const uint32_t body = 0xF2F2F6, shade = 0xCFCFD9, night = 0x17171B, amber = 0xFFA21F;

  if (p.orbit)
    for (int i = 0; i < 3; i++) {
      float a = p.orbit / 420.0f - i * 0.42f, size = (6 - i * 1.4f) * k;
      shape(layer, cx + cosf(a) * 38 * k, cy + sinf(a) * 38 * k, size, size, SIGNAL);
    }
  shape(layer, cx - 9 * k, cy + 30 * k, 9 * k, 5 * k, amber);  // feet stay on the ground
  shape(layer, cx + 9 * k, cy + 30 * k, 9 * k, 5 * k, amber);
  triangle(layer, x - 24 * k, y - 12 * k, x - 22 * k, y - 32 * k, x - 6 * k, y - 22 * k, body);  // ears
  triangle(layer, x + 24 * k, y - 12 * k, x + 22 * k, y - 32 * k, x + 6 * k, y - 22 * k, body);
  shape(layer, x - 24 * k, y + (9 - p.flap) * k, 13 * k, 27 * k, shade);  // wings
  shape(layer, x + 24 * k, y + (9 - p.flap) * k, 13 * k, 27 * k, shade);
  shape(layer, x, y + 1 * k, 50 * k, 54 * k, body, lroundf(23 * k));
  shape(layer, x, y + 17 * k, 26 * k, 17 * k, shade);  // belly
  if (p.carve >= 0) dotHalf(layer, x, y, k, p.carve, p.flap);
  for (int side = -1; side <= 1; side += 2) {
    float ex = x + side * 11.5f * k, ey = y - 7 * k;
    if (p.wear == WEAR_GLASSES) shape(layer, ex, ey, 28 * k, 28 * k, SIGNAL);  // a rim round each eye
    shape(layer, ex, ey, 23 * k, 23 * k, night);
    if (p.love) {
      shape(layer, ex - 3.4f * k, ey - 1.5f * k, 8 * k, 8 * k, SIGNAL);
      shape(layer, ex + 3.4f * k, ey - 1.5f * k, 8 * k, 8 * k, SIGNAL);
      triangle(layer, ex - 7.2f * k, ey, ex + 7.2f * k, ey, ex, ey + 8 * k, SIGNAL);
    } else if (p.happy || p.wink == side) {  // closed, smiling
      stroke(layer, ex - 6 * k, ey + 2 * k, ex, ey - 3 * k, max(2L, lroundf(3 * k)), amber);
      stroke(layer, ex, ey - 3 * k, ex + 6 * k, ey + 2 * k, max(2L, lroundf(3 * k)), amber);
    } else if (p.dizzy) {
      float a = millis() / 90.0f * side;
      shape(layer, ex, ey, 14 * k, 14 * k, amber);
      shape(layer, ex, ey, 9 * k, 9 * k, night);
      shape(layer, ex + cosf(a) * 4 * k, ey + sinf(a) * 4 * k, 5 * k, 5 * k, amber);
    } else {
      float px = ex + p.lookX * 2.4f * k, py = ey + p.lookY * 2.4f * k;
      shape(layer, px, py, 15 * k, 15 * k * max(0.1f, p.open), amber);
      if (p.open > 0.5f) {
        shape(layer, px, py, 8 * k, 8 * k, night);
        shape(layer, px + 2 * k, py - 2 * k, 3.5f * k, 3.5f * k, PAPER);
      }
    }
    if (p.brow) {  // a lid that slants: down to the beak when cross, down outwards when sad
      float inner = ey - (p.brow > 0 ? 4 : 11) * k, outer = ey - (p.brow > 0 ? 11 : 4) * k;
      stroke(layer, ex - side * 11 * k, inner, ex + side * 11 * k, outer, max(2L, lroundf(5 * k)), body);
    }
  }
  // the beak: round at the top, drawn in to a point, shaded on one side
  shape(layer, x, y + 4.5f * k, 8 * k, 6 * k, amber);
  triangle(layer, x - 3.9f * k, y + 5 * k, x + 3.9f * k, y + 5 * k, x, y + 13 * k, amber);
  triangle(layer, x, y + 2.5f * k, x + 3.9f * k, y + 5 * k, x, y + 13 * k, 0xD98310);
  drawWear(layer, x, y, k, p.wear);
  if (p.sweat) {  // a bead of sweat, grey so it shows on white and black
    float fall = millis() / 40 % 9;
    shape(layer, x + 27 * k, y + (-14 + fall) * k, 7 * k, 7 * k, 0x9C9CA6);
    triangle(layer, x + 23.6f * k, y + (-15 + fall) * k, x + 30.4f * k, y + (-15 + fall) * k, x + 27 * k,
             y + (-23 + fall) * k, 0x9C9CA6);
  }
  if (p.alert) {
    shape(layer, cx + 28 * k, cy - 28 * k, 19 * k, 19 * k, 0xFF3B30);
    shape(layer, cx + 28 * k, cy - 30 * k, 3 * k, 8 * k, PAPER, 1);
    shape(layer, cx + 28 * k, cy - 23 * k, 3 * k, 3 * k, PAPER);
  }
}

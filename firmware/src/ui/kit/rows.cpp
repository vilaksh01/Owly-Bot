// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "ui/kit/rows.h"

#include "core/lang.h"
#include "core/settings.h"
#include "core/look/theme.h"
#include "hal/fx.h"
#include "ui/kit/draw.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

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

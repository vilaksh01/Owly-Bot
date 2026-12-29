// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The notification centre: everything recent, newest first.
#include "apps/apps.h"
#include "core/built_from.h"
#include "net/ble.h"
#include "core/settings.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static uint32_t openUid = 0;  // the message being read, 0 = the list

// Only the iPhone sends notifications of its own; the rest came from a computer or Owly itself.
static String sourceOf(const Note& n) { return n.fromPhone ? "Phone" : n.source.length() ? n.source : "Owly"; }

// Swipe one message sideways to clear just that one. A card turns red once letting go will do it.
static const int SWIPE_START = 14, SWIPE_CLEARS = 90;
static lv_point_t pressedAt;
static int dragged = 0;
static bool swiping = false;

static void onSwipe(lv_event_t* e) {
  lv_obj_t* c = (lv_obj_t*)lv_event_get_current_target(e);
  lv_obj_t* list = lv_obj_get_parent(c);
  lv_indev_t* finger = lv_indev_active();
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_PRESSED) {
    lv_indev_get_point(finger, &pressedAt);
    swiping = false;
    dragged = 0;
  } else if (code == LV_EVENT_PRESSING) {
    lv_point_t now;
    lv_indev_get_point(finger, &now);
    int dx = now.x - pressedAt.x, dy = now.y - pressedAt.y;
    if (!swiping && !lv_indev_get_scroll_obj(finger) && abs(dx) > SWIPE_START && abs(dx) > 2 * abs(dy)) {
      swiping = true;
      lv_obj_set_scroll_dir(list, LV_DIR_NONE);  // the list holds still while a card moves
    }
    if (!swiping) return;
    dragged = dx;
    lv_obj_set_style_translate_x(c, dx, 0);
    lv_obj_set_style_bg_color(c, hex(abs(dx) >= SWIPE_CLEARS ? pal->accent : pal->card), 0);
  } else if (swiping) {  // let go
    lv_obj_set_scroll_dir(list, LV_DIR_VER);
    if (code == LV_EVENT_RELEASED && abs(dragged) >= SWIPE_CLEARS) {
      bleDismiss((uint32_t)(uintptr_t)lv_event_get_user_data(e));  // calls are left alone on the phone
      rebuildPage();
    } else {
      lv_obj_set_style_translate_x(c, 0, 0);
      lv_obj_set_style_bg_color(c, hex(pal->card), 0);
    }
    dragged = 0;
  }
}

static void onOpenNote(lv_event_t* e) {
  if (swiping) return;  // that touch was a swipe
  openUid = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  rebuildPage();
}

static void clearOpen() {
  int at = -1;
  for (int i = 0; i < st.noteCount; i++)
    if (st.notes[i].uid == openUid) at = i;
  if (at < 0) return;
  uint32_t next = st.noteCount > 1 ? st.notes[at + 1 < st.noteCount ? at + 1 : at - 1].uid : 0;
  bleDismiss(openUid);
  openUid = next;  // on to the one that followed
  rebuildPage();
}

static void onClear(lv_event_t*) { clearOpen(); }
static void onBack(lv_event_t*) { goBack(); }
static void onClearAll(lv_event_t*) {
  while (st.noteCount) bleDismiss(st.notes[0].uid);
  st.unread = 0;
  rebuildPage();
}

// The message being read, or all of them. Other news, such as an agent at work, leaves the page alone.
static BuiltFrom made;
static BuiltFrom keyOf() {
  BuiltFrom k;
  auto add = [&k](const Note& n) {
    k.number(n.uid).number(n.fromPhone).text(n.app.c_str()).text(n.title.c_str()).text(n.body.c_str());
    k.text(n.at.c_str()).text(n.source.c_str());
  };
  for (int i = 0; i < st.noteCount && openUid; i++)
    if (st.notes[i].uid == openUid) return add(st.notes[i]), k;
  for (int i = 0; i < st.noteCount; i++) add(st.notes[i]);
  return k;
}
static bool update() { return keyOf() == made; }

static void build(lv_obj_t* scr) {
  made = keyOf();
  for (int i = 0; i < st.noteCount && openUid; i++) {
    Note& n = st.notes[i];
    if (n.uid != openUid) continue;
    lv_obj_t* c = box(scr, 8, 30, 304, 156, pal->card, 18);
    lv_obj_set_scrollable(c, true);
    lv_obj_set_clickable(c, true);
    lv_obj_set_scroll_dir(c, LV_DIR_VER);
    appBadge(c, 12, 9, 26, n.app, false);
    label(c, n.app + "  -  " + sourceOf(n) + "  " + n.at, &owlyFont12, pal->dim, 46, 15, 246);
    lv_obj_t* t = label(c, n.title, &owlyFont16, pal->text, 12, 38);
    lv_obj_set_width(t, 280);
    lv_obj_update_layout(t);
    lv_obj_t* body = label(c, n.body, &owlyFont14, pal->text, 12, 44 + lv_obj_get_height(t));
    lv_obj_set_width(body, 280);
    pressable(button(scr, "Back", 8, BOTTOM - KEY_H, 148, KEY_H, pal->raised, pal->text), onBack);
    pressable(button(scr, LV_SYMBOL_TRASH "  Clear", 164, BOTTOM - KEY_H, 148, KEY_H, pal->accent, PAPER), onClear);
    return;
  }
  openUid = 0;
  if (!st.noteCount) {
    lv_obj_t* art = iconTile(scr, 128, 76, 64, pal->raised, Icon::Inbox);
    (void)art;
    lv_obj_align(label(scr, "All caught up", &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 44);
    return;
  }
  lv_obj_t* list = makeList(scr);
  for (int i = 0; i < st.noteCount; i++) {
    Note& n = st.notes[i];
    lv_obj_t* c = card(list, 66);
    appBadge(c, 10, 15, 36, n.app, false);
    label(c, n.app + "  -  " + sourceOf(n), &owlyFont12, pal->dim, 56, 6, 184);
    lv_obj_align(label(c, n.at, &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_RIGHT, -12, 6);
    label(c, n.title, &owlyFont14, pal->text, 56, 24, 236);
    label(c, cfg.hide ? String("Tap to read") : n.body, &owlyFont12, pal->dim, 56, 44, 236);
    pressable(c, onOpenNote, (intptr_t)n.uid);
    lv_obj_set_gesture_bubble(c, false);  // sideways here is not "go back"
    for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
      lv_obj_add_event_cb(c, onSwipe, code, (void*)(uintptr_t)n.uid);
  }
  pressable(button(list, "Clear all", 0, 0, 304, 44, pal->raised, pal->text), onClearAll);
}

static void action() {  // open the newest, or clear the one being read
  if (openUid) {
    clearOpen();
  } else if (st.noteCount) {
    openUid = st.notes[0].uid;
    rebuildPage();
  }
}

static bool back() {
  if (!openUid) return false;
  openUid = 0;
  return true;
}
static void enter() { openUid = 0; }

const App inboxApp = {"Inbox", build, nullptr, action, back, enter, true, nullptr, nullptr, 0, 0, update};

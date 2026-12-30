// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The banner that drops from the top for a moment.
#include <lvgl.h>

#include "core/settings.h"
#include "core/state.h"
#include "hal/fx.h"
#include "net/ble.h"
#include "services/friends.h"
#include "services/play.h"
#include "services/screenshot.h"
#include "ui/fonts.h"
#include "ui/quick.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static const uint32_t TOAST_MS = 5500;
static const int TOAST_SWIPE = 70;  // how far a banner is dragged before it is cleared
static lv_obj_t* toastBox;
static uint32_t toastShown = 0, toastSeen = 0;

// A popup leads to what it is about. A message is headed "App: sender"; a notice that is only
// news ("Not saved", "Reply copied") leads nowhere and is just put away.
static void onToast(lv_event_t*) {
  toastShown = millis() - TOAST_MS;  // dismiss
  const String& head = st.toast.head;
  bool message = head.indexOf(':') > 0, agent = head == "Agent" || head == "Usage";
  if (head != "Bluetooth" && head != "Wi-Fi" && head != "Screenshot" && !message && !agent) return;
  quickClose();  // or the page would open behind the control panel, where you cannot see it
  if (head == "Screenshot")
    shellApps().showFile(String(SCREENSHOTS) + "/" + st.toast.body);
  else if (head == "Bluetooth")
    showDevices();
  else if (!playModeActive())
    openPage(head == "Wi-Fi" ? WIFI : agent ? AGENTS : INBOX);
}

static void slideY(void* o, int32_t y) { lv_obj_set_y((lv_obj_t*)o, y); }

static void slide(lv_obj_t* o, int from, int to) {
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, o);
  lv_anim_set_exec_cb(&a, slideY);
  lv_anim_set_values(&a, from, to);
  lv_anim_set_duration(&a, 240);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

// As on a phone: swipe the banner sideways to clear that message (on the iPhone too, where
// iOS allows it), or up to put the banner away and keep the message.
static void onToastDrag(lv_event_t* e) {
  static lv_point_t from;
  static int dx = 0, dy = 0;
  lv_obj_t* banner = lv_event_get_target_obj(e);
  lv_event_code_t code = lv_event_get_code(e);
  lv_point_t at;
  lv_indev_get_point(lv_indev_active(), &at);
  if (code == LV_EVENT_PRESSED) {
    from = at, dx = dy = 0;
  } else if (code == LV_EVENT_PRESSING) {
    dx = at.x - from.x, dy = at.y - from.y;
    toastShown = millis();  // it stays while a finger is on it
    if (abs(dx) <= abs(dy)) return;
    lv_obj_set_style_translate_x(banner, dx, 0);
    lv_obj_set_style_bg_color(banner, hex(abs(dx) >= TOAST_SWIPE ? pal->accent : pal->raised), 0);
  } else if (abs(dx) >= TOAST_SWIPE && abs(dx) > abs(dy)) {
    if (st.toast.uid) bleDismiss(st.toast.uid);
    lv_obj_delete_async(banner);
    toastBox = nullptr;
    fxTap();
  } else if (-dy >= TOAST_SWIPE / 2) {
    toastShown = millis() - TOAST_MS;  // it slides away at the next look
  } else {
    lv_obj_set_style_translate_x(banner, 0, 0);
    lv_obj_set_style_bg_color(banner, hex(pal->raised), 0);
  }
}

bool uiCovered() {
  for (uint32_t i = 0; i < lv_obj_get_child_count(lv_layer_top()); i++) {
    lv_obj_t* layer = lv_obj_get_child(lv_layer_top(), i);
    if (layer != toastBox && !lv_obj_is_hidden(layer)) return true;  // a notice only drops over the top
  }
  return false;
}

void uiHush() {
  toastSeen = st.toast.atMs;
  if (toastBox) lv_obj_delete(toastBox);
  toastBox = nullptr;
}

void toastPoll() {
  static bool leaving = false;
  // Nothing drops over a screen that wants an answer or your typing. The message is still in Inbox.
  if (askOpen() || callOpen() || ringOpen() || passkeyOpen() || typingOpen() || shellApps().settingUp() || friendsShowing()) {
    toastSeen = st.toast.atMs;
    if (toastBox) {
      lv_obj_delete(toastBox);
      toastBox = nullptr;
    }
    return;
  }
  if (st.toast.atMs && st.toast.atMs != toastSeen) {
    toastSeen = st.toast.atMs;
    if (toastBox) lv_obj_delete(toastBox);
    toastBox = box(lv_layer_top(), 6, -84, 308, 72, pal->raised, 22);
    lv_obj_set_style_border_width(toastBox, 1, 0);  // lifts it off whatever is behind
    lv_obj_set_style_border_color(toastBox, hex(pal->card), 0);
    // Message toasts are headed "App: sender"; the rest are headed by who is speaking.
    int colon = st.toast.head.indexOf(':');
    String from = colon > 0 ? st.toast.head.substring(0, colon) : st.toast.head;
    String title = colon > 0 ? st.toast.head.substring(colon + 2) : st.toast.body;
    String text = colon <= 0 ? String() : cfg.hide ? String("Tap to read") : st.toast.body;
    appBadge(toastBox, 11, 16, 38, from, from == "Agent" && st.toast.body.indexOf("needs you") >= 0);
    label(toastBox, from, &owlyFont12, pal->dim, 60, 7, 190);
    lv_obj_align(label(toastBox, "now", &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_RIGHT, -14, 7);
    if (text.length()) {
      marquee(label(toastBox, title, &owlyFont14, pal->text, 60, 25, 236));
      label(toastBox, text, &owlyFont12, pal->dim, 60, 47, 236);
    } else {  // two lines for what it says
      lv_obj_t* said = label(toastBox, "", &owlyFont14, pal->text, 60, 26);
      lv_obj_set_size(said, 236, 2 * lv_font_get_line_height(&owlyFont14) + 2);
      lv_label_set_long_mode(said, LV_LABEL_LONG_MODE_DOTS);
      lv_obj_update_layout(said);  // the dots are placed by the size in force when the text is set
      lv_label_set_text(said, title.c_str());
    }
    pressable(toastBox, onToast);
    lv_obj_add_event_cb(toastBox, onToastDrag, LV_EVENT_PRESSED, nullptr);
    lv_obj_add_event_cb(toastBox, onToastDrag, LV_EVENT_PRESSING, nullptr);
    lv_obj_add_event_cb(toastBox, onToastDrag, LV_EVENT_RELEASED, nullptr);
    slide(toastBox, -84, 6);
    toastShown = millis();
    leaving = false;
  }
  if (!toastBox) return;
  if (!leaving && millis() - toastShown >= TOAST_MS) {
    slide(toastBox, 6, -84);
    leaving = true;
  }
  if (leaving && millis() - toastShown >= TOAST_MS + 300) {
    lv_obj_delete(toastBox);
    toastBox = nullptr;
  }
}

bool toastWaiting() { return st.toast.atMs && st.toast.atMs != toastSeen; }

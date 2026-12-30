// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// A call on the iPhone. The sound stays there; Owly shows who it is and can answer or end it.
#include <Arduino.h>

#include "core/settings.h"
#include "hal/input.h"
#include "hal/saving.h"
#include "core/state.h"
#include "hal/fx.h"
#include "net/ble.h"
#include "ui/fonts.h"
#include "ui/views/quick.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static lv_obj_t* callLayer;
static bool callHidden = false;
static uint32_t callOpened = 0;
static int callShown = -1;  // which call and state the screen was built for
static bool callArmed = false;

static void hideCall() {
  if (callLayer) lv_obj_delete(callLayer);
  callLayer = nullptr;
}
static void onAccept(lv_event_t*) {
  if (callArmed) bleCall(true);
}
static void onDecline(lv_event_t*) {
  if (callArmed) bleCall(false), callHidden = true;
}
static void onHideCall(lv_event_t*) { callHidden = true; }
static void onEndCall(lv_event_t*) { bleCall(false), callHidden = true; }

static void ringSize(void* ring, int32_t size) {
  lv_obj_set_size((lv_obj_t*)ring, size, size);
  lv_obj_set_pos((lv_obj_t*)ring, 160 - size / 2, 66 - size / 2);
  lv_obj_set_style_border_opa((lv_obj_t*)ring, map(size, 72, 86, 255, 40), 0);
}

// A large round button with its name underneath, like a phone's.
static void callButton(int cx, const char* symbol, const char* name, uint32_t fill, lv_event_cb_t tapped) {
  lv_obj_t* b = box(callLayer, cx - 34, 144, 68, 68, fill, LV_RADIUS_CIRCLE);
  lv_obj_center(label(b, symbol, &owlyFont20, PAPER, 0, 0));
  lv_obj_set_ext_click_area(b, 12);
  pressable(b, tapped);
  lv_obj_align(label(callLayer, name, &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, cx - 160, 219);
}

static String initialOf(const String& name) {  // the first letter, however many bytes it takes
  if (!name.length()) return "?";
  int n = 1;
  while (n < (int)name.length() && (name[n] & 0xC0) == 0x80) n++;
  String first = name.substring(0, n);
  if (n == 1) first.toUpperCase();
  return first;
}

static void showCall() {
  callLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(callLayer, true);
  label(callLayer, st.call.app, &owlyFont14, pal->text, 14, 10, 90);
  label(callLayer, st.call.ringing ? "incoming" : "on a call", &owlyFont12, GO_GREEN, 14, 30, 90);
  lv_obj_t* hide = button(callLayer, "Hide", 244, 6, 68, 34, pal->card, pal->text);
  lv_obj_set_ext_click_area(hide, 8);
  pressable(hide, onHideCall);

  lv_obj_t* ring = box(callLayer, 124, 30, 72, 72, pal->bg, LV_RADIUS_CIRCLE);
  lv_obj_set_style_bg_opa(ring, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(ring, 2, 0);
  lv_obj_set_style_border_color(ring, hex(GO_GREEN), 0);
  lv_obj_t* face = box(callLayer, 126, 32, 68, 68, pal->raised, LV_RADIUS_CIRCLE);
  lv_obj_center(label(face, initialOf(st.call.who), &owlyFont20, pal->text, 0, 0));
  if (st.call.ringing && !saving()) {
    lv_anim_t pulse;
    lv_anim_init(&pulse);
    lv_anim_set_var(&pulse, ring);
    lv_anim_set_exec_cb(&pulse, ringSize);
    lv_anim_set_values(&pulse, 72, 86);
    lv_anim_set_duration(&pulse, 1100);
    lv_anim_set_repeat_count(&pulse, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&pulse);
  }

  lv_obj_t* who = label(callLayer, st.call.who, &owlyFont20, pal->text, 10, 108, 300);
  lv_obj_set_style_text_align(who, LV_TEXT_ALIGN_CENTER, 0);
  if (st.call.ringing) {
    if (st.call.canEnd) callButton(64, LV_SYMBOL_CLOSE, "Decline", SIGNAL, onDecline);
    if (st.call.canAccept) callButton(256, LV_SYMBOL_CALL, "Accept", GO_GREEN, onAccept);
    lv_obj_t* where = label(callLayer, "Sound stays\non your iPhone", &owlyFont12, pal->dim, 0, 0);
    lv_obj_set_style_text_align(where, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(where, LV_ALIGN_TOP_MID, 0, 162);
  } else if (st.call.canEnd) {
    confirmButton(callLayer, "End call", "Tap again to end", 60, 146, 200, 60, onEndCall);
  }
  callOpened = millis();
  callArmed = false;
}

void uiShowCall() {
  callHidden = false;
  callShown = -1;
}

void callPoll() {
  if (!st.call.ringing && !st.call.active) {
    hideCall();
    callShown = -1;
    callHidden = false;
    return;
  }
  int now = (int)(st.call.uid * 4) + st.call.ringing * 2 + st.call.active;
  if (now != callShown) {
    // It opens by itself only when ringing, or when you answered from this screen.
    bool was = callLayer != nullptr;
    hideCall();
    callShown = now;
    callHidden = !st.call.ringing && !was;
  }
  static uint32_t rang = 0;
  if (st.call.ringing && !callHidden && millis() - rang > 2600) {
    rang = millis();
    alert(Alert::Strong, GO_GREEN);
  }
  if (callHidden) return hideCall();
  if (!callLayer) {
    uiWake();
    quickClose();
    showCall();
  }
  lv_obj_move_foreground(callLayer);
  stayAwake();
  // A finger or a circle already down when the call arrived must not answer it.
  if (!callArmed) {
    callArmed = millis() - callOpened > 700 && !input::fingers();
    return;
  }
  if (input::clicked(input::LEFT) && st.call.ringing) onDecline(nullptr);
  else if (input::clicked(input::RIGHT) && st.call.ringing) onAccept(nullptr);
  else if (input::clicked(input::MIDDLE)) callHidden = true;
}

bool callOpen() { return callLayer; }

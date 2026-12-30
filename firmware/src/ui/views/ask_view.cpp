// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// An agent wants an answer: hold to approve, or choose one.
#include <Arduino.h>

#include "core/state.h"
#include "hal/input.h"
#include "services/protocol.h"
#include "ui/fonts.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static const uint32_t HOLD_MS = 800;

static lv_obj_t *askLayer, *askBar, *askButton, *askHint;
static String askId;
static uint32_t holdStart = 0;
static bool armed = false;

static void onDeny(lv_event_t*) { protocolDecide(false); }
static void onLater(lv_event_t*) { protocolLater(); }

static void onChoose(lv_event_t* e) {
  if (millis() - st.ask.sinceMs > 700) protocolChoose((int)(intptr_t)lv_event_get_user_data(e));
}

// A question from the agent: its answers are the buttons. The cross hands it back to the computer.
static void openQuestion() {
  askButton = nullptr;
  lv_obj_t* text = label(askLayer, "", &owlyFont14, pal->text, 10, 6);
  lv_obj_set_size(text, 250, 3 * lv_font_get_line_height(&owlyFont14) + 2);
  lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_DOTS);
  lv_obj_update_layout(text);
  lv_label_set_text(text, st.ask.hint.c_str());
  lv_obj_t* close = button(askLayer, LV_SYMBOL_CLOSE, 268, 8, 44, 40, pal->raised, pal->text);
  lv_obj_set_ext_click_area(close, 6);
  pressable(close, onLater);
  for (int i = 0; i < st.ask.optionCount; i++) {
    lv_obj_t* b = box(askLayer, 8, 62 + i * 44, 304, 40, pal->card, 14);
    lv_obj_set_style_bg_color(b, hex(pal->raised), LV_STATE_PRESSED);
    lv_obj_align(label(b, st.ask.options[i], &owlyFont16, pal->text, 0, 0, 280), LV_ALIGN_LEFT_MID, 14, 0);
    pressable(b, onChoose, i);
  }
}

static void openAsk() {
  askId = st.ask.id;
  armed = false;
  holdStart = 0;
  askLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(askLayer, true);  // nothing underneath can be touched
  if (st.ask.optionCount) return openQuestion();
  askButton = nullptr;
  box(askLayer, 14, 10, 8, 40, pal->warn, 4);
  label(askLayer, "Allow " + st.ask.tool + "?", &owlyFont20, pal->text, 32, 8, 280);
  String who = st.ask.agent;
  if (st.ask.account.length()) who += "  " + st.ask.account;
  if (st.ask.host.length()) who += "  on " + st.ask.host;
  label(askLayer, who, &owlyFont12, pal->dim, 32, 36, 280);

  lv_obj_t* code = box(askLayer, 8, 58, 304, 120, pal->card, 14);
  lv_obj_t* hint = label(code, st.ask.hint, &lv_font_unscii_16, pal->text, 10, 10);
  lv_obj_set_width(hint, 288);
  lv_obj_set_style_text_line_space(hint, 3, 0);

  lv_obj_t* deny = button(askLayer, "Deny", 8, BOTTOM - 46, 96, 46, pal->raised, pal->accent);
  pressable(deny, onDeny);
  lv_obj_t* later = button(askLayer, "Later", 112, BOTTOM - 46, 96, 46, pal->raised, pal->text);
  pressable(later, onLater);

  askButton = box(askLayer, 216, BOTTOM - 46, 96, 46, pal->raised, 23);
  lv_obj_set_clickable(askButton, true);
  askBar = lv_bar_create(askButton);
  lv_obj_remove_style_all(askBar);
  lv_obj_set_size(askBar, 96, 46);
  lv_obj_set_style_radius(askBar, 23, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(askBar, hex(pal->accent), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(askBar, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_bar_set_range(askBar, 0, HOLD_MS);
  lv_obj_set_clickable(askBar, false);
  askHint = label(askButton, "Approve", &owlyFont16, pal->text, 0, 0);
  lv_obj_center(askHint);
}

void askPoll() {
  if (askLayer && (!st.ask.active || st.ask.id != askId)) {
    lv_obj_delete(askLayer);
    askLayer = nullptr;
  }
  if (!st.ask.active) return;
  if (!askLayer) {
    uiWake();
    typingClose(false);
    openAsk();
  }
  if (callOpen()) return;  // the circles belong to the call
  if (!askButton) {       // a question: the middle circle leaves it for the computer
    if (input::clicked(input::MIDDLE)) protocolLater();
    return;
  }
  bool down = lv_obj_has_state(askButton, LV_STATE_PRESSED) || input::isDown(input::RIGHT);
  if (!down && millis() - st.ask.sinceMs > 1000) armed = true;  // ignore a finger already down
  if (input::clicked(input::LEFT) && armed) {
    protocolDecide(false);
    return;
  }
  if (input::clicked(input::MIDDLE) && armed) {
    protocolLater();
    return;
  }
  uint32_t held = 0;
  if (down && armed) {
    if (!holdStart) holdStart = millis();
    held = millis() - holdStart;
  } else {
    holdStart = 0;
  }
  int value = min(held, HOLD_MS);
  if (lv_bar_get_value(askBar) != value) {
    lv_bar_set_value(askBar, value, LV_ANIM_OFF);
    lv_label_set_text(askHint, "Approve");  // the filling bar says the rest
  }
  if (held >= HOLD_MS) protocolDecide(true);
}

bool askOpen() { return askLayer; }

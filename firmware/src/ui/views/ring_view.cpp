// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// An alarm, a timer or a reminder is ringing.
#include <Arduino.h>

#include "core/state.h"
#include "hal/input.h"
#include "services/alarms.h"
#include "ui/fonts.h"
#include "ui/views/quick.h"
#include "ui/shell.h"
#include "ui/touch.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static lv_obj_t* ringLayer = nullptr;
static uint32_t ringOpened = 0;

// Buttons answer only after a moment, so a finger already on its way cannot silence it unseen.
static bool ringArmed() { return millis() - ringOpened > 700; }
static void onRingStop(lv_event_t*) {
  if (ringArmed()) ringStop();
}
static void onRingDone(lv_event_t*) {
  if (ringArmed()) ringDone();
}
static void onRingLater(lv_event_t*) {
  if (ringArmed()) ringLater();
}

void ringPoll() {
  if (!ringing()) {
    if (ringLayer) {
      lv_obj_delete(ringLayer);
      ringLayer = nullptr;
      st.rebuild = true;
    }
    return;
  }
  stayAwake();
  if (!ringLayer) {
    uiWake();
    quickClose();
    ringOpened = millis();
    bool timer = ringingIsTimer(), task = ringingIsReminder();
    ringLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
    lv_obj_set_clickable(ringLayer, true);
    lv_obj_align(label(ringLayer, task ? "REMINDER" : timer ? "TIME IS UP" : "ALARM", &owlyFont14, SIGNAL, 0, 0),
                 LV_ALIGN_TOP_MID, 0, 18);
    lv_obj_t* big = label(ringLayer, ringTitle(), task || timer ? &owlyFont20 : &lv_font_montserrat_48, pal->text, 0, 0);
    if (task) {  // your own words: up to two lines
      lv_obj_set_size(big, 288, 2 * lv_font_get_line_height(&owlyFont20));
      lv_label_set_long_mode(big, LV_LABEL_LONG_MODE_DOTS);
      lv_obj_set_style_text_align(big, LV_TEXT_ALIGN_CENTER, 0);
    }
    lv_obj_align(big, LV_ALIGN_TOP_MID, 0, task ? 46 : timer ? 62 : 48);
    lv_obj_t* later = button(ringLayer, task ? "In 10 minutes" : timer ? "One more minute" : "Snooze", 20, 116, 280, 62,
                             SIGNAL, PAPER);
    pressable(later, onRingLater);
    lv_obj_t* stop = button(ringLayer, task ? "Done" : "Stop", 70, 188, 180, 44, pal->card, pal->text);
    pressable(stop, task ? onRingDone : onRingStop);
  }
  lv_obj_move_foreground(ringLayer);
  if (touchSwallowed() || !ringArmed()) return;
  if (input::clicked(input::MIDDLE)) ringLater();
  else if (input::clicked(input::LEFT) || input::clicked(input::RIGHT)) ringStop();
}

bool ringOpen() { return ringLayer; }

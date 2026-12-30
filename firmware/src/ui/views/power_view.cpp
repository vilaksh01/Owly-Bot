// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The battery and the power button: the charging screen, warnings, the processor's speed and switching off.
#include <Arduino.h>

#include "core/settings.h"
#include "hal/board.h"
#include "hal/input.h"
#include "hal/saving.h"
#include "core/state.h"
#include "hal/fx.h"
#include "hal/power.h"
#include "services/play.h"
#include "services/switch_off.h"
#include "ui/fonts.h"
#include "ui/views/quick.h"
#include "ui/views/saver.h"
#include "ui/shell.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"

static lv_obj_t* chargeLayer;
static uint32_t chargeAt = 0;

void chargeClose() {
  if (!chargeLayer) return;
  lv_obj_delete_async(chargeLayer);
  chargeLayer = nullptr;
}

static void onCloseCharge(lv_event_t*) { chargeClose(); }

static void drawCharge(lv_event_t* e) {
  float t = min(1.0f, (millis() - chargeAt) / 700.0f);
  t = 1 - (1 - t) * (1 - t);  // ease out
  drawBattery(lv_event_get_layer(e), 82, 62, 150, 68, lroundf(batteryPercent() * t), true, pal->bg);
}

void chargeShow() {
  chargeClose();
  chargeAt = millis();
  chargeLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(chargeLayer, true);
  lv_obj_add_event_cb(chargeLayer, drawCharge, LV_EVENT_DRAW_MAIN_END, nullptr);
  lv_obj_add_event_cb(chargeLayer, onCloseCharge, LV_EVENT_CLICKED, nullptr);
  lv_obj_align(label(chargeLayer, String(batteryPercent()) + "%", &lv_font_montserrat_48, pal->text, 0, 0),
               LV_ALIGN_TOP_MID, 0, 148);
  lv_obj_align(label(chargeLayer, batteryPercent() >= 100 ? "Charged" : "Charging", &owlyFont16, GO_GREEN, 0, 0),
               LV_ALIGN_TOP_MID, 0, 206);
}

void powerViewPoll() {
  bool arrived = powerPoll(uiScreenOn());
  if (arrived && !st.ask.active && !splashOpen()) {
    uiWake();
    chargeShow();
    fxCharge(batteryPercent());
  }
  if (!cableIn()) chargeClose();

  static uint32_t last = 0;
  if (millis() - last >= 500) {
    last = millis();
    int warn = powerWarning();
    if (warn > 0) {
      toast("Battery " + String(warn) + "%", "Connect to power", SIGNAL);
      alert(Alert::Normal, SIGNAL);
    } else if (warn == 0) {
      powerOffNow(false);  // while the card can still be written safely
    }
    // The one place that sets the processor's speed: full while you are using it, a step down
    // on battery when it is only showing something, slowest when dark or saving.
    bool watching = saverRunning() || uiIdleMs() > 5000;
    int mhz = playModeActive() ? 240 : !uiScreenOn() || saving() ? 80 : !cableIn() && watching ? 160 : 240;
    if (board::speed() != mhz) board::setSpeed(mhz);
  }
  if (!chargeLayer) return;
  if (millis() - chargeAt > 2600 || st.ask.active) chargeClose();
  else if (millis() - chargeAt < 750) lv_obj_invalidate(chargeLayer);
}

// ---- the power button ----
// As on a phone: a press turns the screen off or on, holding it offers to switch off.
static lv_obj_t *powerLayer, *powerKnob, *powerHint;
static uint32_t powerAsked = 0, powerDue = 0;
static bool powerRestart = false;
static const int KNOB_FROM = 6, KNOB_TO = 222;

void powerMenuClose() {
  if (!powerLayer) return;
  lv_obj_delete_async(powerLayer);
  powerLayer = nullptr;
  powerDue = 0;
}

static void startPowerOff(bool restart) {
  powerRestart = restart;
  powerDue = millis() + 900;  // long enough to see it happen
  lv_obj_clean(powerLayer);
  lv_obj_set_style_bg_opa(powerLayer, LV_OPA_COVER, 0);
  lv_obj_center(label(powerLayer, restart ? "Restarting" : "Shutting down", &owlyFont20, PAPER, 0, 0));
  fxTone(restart ? 880 : 520, 140);
}

static void knobTo(int x) {
  lv_obj_set_x(powerKnob, x);
  lv_obj_set_style_text_opa(powerHint, 255 - (x - KNOB_FROM) * 255 / (KNOB_TO - KNOB_FROM), 0);
}

static void onKnob(lv_event_t* e) {
  static int grab = 0;
  lv_event_code_t code = lv_event_get_code(e);
  lv_point_t at;
  lv_indev_get_point(lv_indev_active(), &at);
  powerAsked = millis();
  if (code == LV_EVENT_PRESSED) {
    grab = at.x - lv_obj_get_x(powerKnob);
  } else if (code == LV_EVENT_PRESSING) {
    knobTo(constrain((int)at.x - grab, KNOB_FROM, KNOB_TO));
  } else if (lv_obj_get_x(powerKnob) > KNOB_TO - 24) {  // released at the end
    startPowerOff(false);
  } else {
    knobTo(KNOB_FROM);
  }
}

static void onPowerCancel(lv_event_t*) { powerMenuClose(); }
static void onRestart(lv_event_t*) { startPowerOff(true); }

static void roundChoice(int cx, const char* symbol, const char* name, lv_event_cb_t tapped) {
  lv_obj_t* b = box(powerLayer, cx - 30, 146, 60, 60, 0x2C2C32, LV_RADIUS_CIRCLE);
  lv_obj_center(label(b, symbol, &owlyFont20, PAPER, 0, 0));
  lv_obj_set_ext_click_area(b, 8);
  pressable(b, tapped);
  lv_obj_t* t = label(powerLayer, name, &owlyFont12, PAPER, 0, 0);
  lv_obj_align(t, LV_ALIGN_TOP_MID, cx - 160, 214);
}

void uiShowPowerMenu() {
  if (powerLayer) return;
  uiWake();
  quickClose();
  powerAsked = millis();
  powerLayer = box(lv_layer_top(), 0, 0, 320, 240, 0x000000, 0);
  lv_obj_set_style_bg_opa(powerLayer, 235, 0);
  lv_obj_set_clickable(powerLayer, true);
  lv_obj_t* track = box(powerLayer, 20, 38, 280, 64, 0x2C2C32, 32);
  powerHint = label(track, "slide to power off", &owlyFont16, 0xD8D8DE, 0, 0);
  lv_obj_align(powerHint, LV_ALIGN_CENTER, 26, 0);
  powerKnob = box(track, KNOB_FROM, 6, 52, 52, PAPER, LV_RADIUS_CIRCLE);
  lv_obj_center(label(powerKnob, LV_SYMBOL_POWER, &owlyFont20, SIGNAL, 0, 0));
  lv_obj_set_clickable(powerKnob, true);
  lv_obj_set_ext_click_area(powerKnob, 14);
  for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
    lv_obj_add_event_cb(powerKnob, onKnob, code, nullptr);
  roundChoice(100, LV_SYMBOL_REFRESH, "Restart", onRestart);
  roundChoice(220, LV_SYMBOL_CLOSE, "Cancel", onPowerCancel);
}

void powerButtonPoll() {
  bool held = input::held(input::POWER), clicked = input::clicked(input::POWER);
  if (millis() < 3000) return;  // the press that switched it on
  if (held) {
    uiShowPowerMenu();
  } else if (clicked) {
    if (powerLayer) {
      powerMenuClose();
    } else if (uiScreenOn()) {
      fxTap();
      screenSleep(true);  // nothing but this button wakes it, so a pocket cannot
    } else {
      uiWake();
    }
  }
  if (!powerLayer) return;
  stayAwake();
  if (powerDue && (int32_t)(millis() - powerDue) >= 0) {
    powerOffNow(powerRestart);
  } else if (!powerDue && millis() - powerAsked > 15000) {
    powerMenuClose();
  }
}

bool chargeOpen() { return chargeLayer; }
bool powerMenuOpen() { return powerLayer; }
void powerMenuKeys() {  // the circles leave the power screen
  if (!powerDue && input::anyCircle(input::clicked)) powerMenuClose();
}

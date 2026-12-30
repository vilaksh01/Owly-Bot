// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What runs along the top of every screen: Back and the title, or the time, and the pill with the links and the battery.
#include <time.h>

#include "core/text/clock_text.h"
#include "core/music/media.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "hal/beat.h"
#include "hal/power.h"
#include "hal/recorder.h"
#include "net/net.h"
#include "services/play.h"
#include "ui/fonts.h"
#include "ui/shell.h"
#include "ui/ui_kit.h"

static lv_obj_t *clockLabel, *btLabel, *iconLabel, *pctLabel, *batteryIcon, *recPill, *recLabel, *listenDot;

static String clockText() {
  if (!st.clockSet) return "--:--";
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return timeOfDay(t.tm_hour, t.tm_min);
}

static bool connected() { return playModeActive() ? playConnected() : st.phone || st.computers; }

static String iconText() {
  String s;
  if (cfg.quiet) s += LV_SYMBOL_MUTE "  ";
  if (netMode() != NetMode::Off) s += LV_SYMBOL_WIFI;
  return s;
}

static String minutesSeconds(uint32_t ms) {
  uint32_t s = ms / 1000;
  char t[12];
  if (s >= 3600)
    snprintf(t, sizeof(t), "%u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
  else
    snprintf(t, sizeof(t), "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  return t;
}

static void drawPillBattery(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  drawBattery(lv_event_get_layer(e), a.x1, a.y1 + 3, 26, 13, batteryPercent(), cableIn(), pal->bg);
}

static void onStatus(lv_event_t*) {
  if (!playModeActive()) showDevices();
}
static lv_obj_t* backDisc;
static void onTitle(lv_event_t*) { goBack(); }
static void onTitleTouch(lv_event_t* e) {  // the drawn disc answers for the invisible area
  lv_obj_set_style_bg_color(backDisc, hex(lv_event_get_code(e) == LV_EVENT_PRESSED ? SIGNAL : pal->card), 0);
}
static void onRecPill(lv_event_t*) { openPage(RECORDER); }
static void onMusic(lv_event_t*) { openPage(REMOTE); }

// Everything on the right is one row, so its items can never run into one another, however wide
// the time or however many of them there are. The title takes what is left.
static lv_obj_t *titleLabel, *headerPill;

static void fitTitle() {
  if (!titleLabel) return;
  lv_obj_update_layout(headerPill);
  int room = lv_obj_get_x(headerPill) - 40 - 6;
  if (lv_obj_get_width(titleLabel) != room) lv_obj_set_width(titleLabel, room);
}

static bool headerMusic = false;
static bool musicInHeader() { return currentPage() != HOME && currentPage() != REMOTE && mediaPlaying() && !playModeActive(); }

void headerBuild(lv_obj_t* scr, const char* title) {
  bool home = currentPage() == HOME || playModeActive();
  titleLabel = nullptr;
  if (home) {
    clockLabel = label(scr, clockText(), &owlyFont16, pal->text, 12, 4);
  } else {
    backDisc = box(scr, 4, 0, 28, 28, pal->card, LV_RADIUS_CIRCLE);
    lv_obj_center(label(backDisc, LV_SYMBOL_LEFT, &owlyFont16, pal->text, 0, 0));
    titleLabel = label(scr, title, &owlyFont16, pal->text, 40, 5, 110);
  }

  // Bluetooth and batteryPercent() in one pill; it opens the Devices panel.
  lv_obj_t* pill = headerPill = box(scr, 0, 0, LV_SIZE_CONTENT, 24, pal->bg, 12);
  if (pageBackdrop()) lv_obj_set_style_bg_opa(pill, LV_OPA_TRANSP, 0);
  lv_obj_align(pill, LV_ALIGN_TOP_RIGHT, -6, 2);
  lv_obj_set_flex_flow(pill, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(pill, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_hor(pill, 7, 0);
  lv_obj_set_style_pad_column(pill, 6, 0);

  // A red pill while a voice note is being recorded.
  recPill = box(pill, 0, 0, 58, 20, SIGNAL, 10);
  box(recPill, 6, 7, 6, 6, PAPER, 3);
  recLabel = label(recPill, "00:00", &owlyFont12, PAPER, 16, 3);
  pressable(recPill, onRecPill);
  if (!recActive()) lv_obj_set_hidden(recPill, true);

  // A dot while the microphone listens for the beat, as on a phone.
  listenDot = box(pill, 0, 0, 8, 8, SIGNAL, 4);
  lv_obj_set_hidden(listenDot, !beatListening());

  if ((headerMusic = musicInHeader())) {
    lv_obj_t* music = equalizer(pill, 0, 0, 16, 14, SIGNAL, true);
    lv_obj_set_ext_click_area(music, 8);
    pressable(music, onMusic);
  }
  btLabel = label(pill, LV_SYMBOL_BLUETOOTH, &owlyFont14, connected() ? pal->text : pal->dim, 0, 0);
  iconLabel = label(pill, iconText(), &owlyFont12, pal->dim, 0, 0);
  if (!home) clockLabel = label(pill, clockText(), &owlyFont12, pal->text, 0, 0);
  pctLabel = label(pill, String(batteryPercent()) + "%", &owlyFont12, pal->text, 0, 0);
  if (!home) lv_obj_set_hidden(pctLabel, batteryPercent() > 20);  // the drawing says enough until it runs low
  batteryIcon = box(pill, 0, 0, 29, 19, pal->bg, 0);
  if (pageBackdrop()) lv_obj_set_style_bg_opa(batteryIcon, LV_OPA_TRANSP, 0);
  lv_obj_add_event_cb(batteryIcon, drawPillBattery, LV_EVENT_DRAW_MAIN_END, nullptr);
  lv_obj_set_ext_click_area(pill, 10);
  pressable(pill, onStatus);
  fitTitle();
}

void headerRefresh() {
  if (!clockLabel) return;
  String c = clockText(), icons = iconText(), pct = String(batteryPercent()) + "%";
  if (c != lv_label_get_text(clockLabel)) lv_label_set_text(clockLabel, c.c_str());
  if (icons != lv_label_get_text(iconLabel)) lv_label_set_text(iconLabel, icons.c_str());
  if (pct != lv_label_get_text(pctLabel)) lv_label_set_text(pctLabel, pct.c_str());
  lv_color_t blue = hex(connected() ? pal->text : pal->dim);
  if (!lv_color_eq(lv_obj_get_style_text_color(btLabel, LV_PART_MAIN), blue)) lv_obj_set_style_text_color(btLabel, blue, 0);
  if (titleLabel) lv_obj_set_hidden(pctLabel, batteryPercent() > 20);
  if (lv_obj_is_hidden(listenDot) == beatListening()) lv_obj_set_hidden(listenDot, !beatListening());
  if (recActive()) {
    lv_obj_set_hidden(recPill, false);
    String t = minutesSeconds(recMillis());
    if (t != lv_label_get_text(recLabel)) lv_label_set_text(recLabel, t.c_str());
  } else {
    lv_obj_set_hidden(recPill, true);
  }
  fitTitle();
  static int shown = -1;
  int now = batteryPercent() * 4 + cableIn() * 2 + (saving() != 0);
  if (now != shown) {
    shown = now;
    lv_obj_invalidate(batteryIcon);
  }
}

void headerBackArea(lv_obj_t* corner) {
  pressable(corner, onTitle);
  for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
    lv_obj_add_event_cb(corner, onTitleTouch, code, nullptr);
}

bool headerStale() { return headerMusic != musicInHeader(); }

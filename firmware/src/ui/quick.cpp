// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The control panel, pulled down from the top right. Laid out like the one on a phone or Mac:
// connections and the player on top, round switches, then the two sliders, on tinted glass.
#include "ui/quick.h"

#include <M5Unified.h>

#include "apps/apps.h"
#include "net/ble.h"
#include "hal/fx.h"
#include "core/media.h"
#include "net/net.h"
#include "services/play.h"
#include "core/settings.h"
#include "core/state.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"

static lv_obj_t *panel = nullptr, *torch = nullptr;
static bool refill = false;
static uint32_t seenState = 0;
static const uint32_t BRIGHT = 0xFFFFFF;

static void fill();
static void slideTo(void* o, int32_t y) { lv_obj_set_y((lv_obj_t*)o, y); }

bool quickShowing() { return panel || torch; }

static void torchOff() {
  if (!torch) return;
  lv_obj_delete_async(torch);
  torch = nullptr;
  fxLight(0, 0);
  M5.Display.setBrightness(screenBrightness());
}

void quickClose() {
  torchOff();
  if (!panel) return;
  lv_obj_delete_async(panel);
  panel = nullptr;
  rebuildPage();
}

static void onTorchTap(lv_event_t*) { torchOff(); }

// ---------------------------------------------------------------- pieces
static lv_obj_t* glass(int x, int y, int w, int h, int radius) {
  lv_obj_t* o = box(panel, x, y, w, h, BRIGHT, radius);
  lv_obj_set_style_bg_opa(o, 30, 0);
  lv_obj_set_style_border_width(o, 1, 0);
  lv_obj_set_style_border_color(o, hex(BRIGHT), 0);
  lv_obj_set_style_border_opa(o, 36, 0);
  return o;
}

static void drawGlyph(lv_event_t* e) {
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  uint32_t data = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
  bool lit = data & 0x100;
  uint32_t behind = BRIGHT;
  if (!lit) {  // the gradient at this height, under the thin white of the button
    int down = constrain((a.y1 + a.y2) / 2, 0, 239) * 255 / 239;
    lv_color_t top = lv_color_mix(hex(SIGNAL), hex(0x101018), 120);
    lv_color_t glassed = lv_color_mix(hex(BRIGHT), lv_color_mix(hex(0x0B0B10), top, down), 34);
    behind = glassed.red << 16 | glassed.green << 8 | glassed.blue;
  }
  drawIcon(lv_event_get_layer(e), (Icon)(data & 0xFF), (a.x1 + a.x2 + 1) / 2.0f, (a.y1 + a.y2 + 1) / 2.0f,
           lv_area_get_width(&a) / 56.0f, lit ? SIGNAL : BRIGHT, behind);
}

// A round switch: white with a coloured icon when on, clear with a white icon when off.
static lv_obj_t* orb(lv_obj_t* parent, int x, int y, int size, Icon icon, bool lit) {
  lv_obj_t* o = box(parent, x, y, size, size, BRIGHT, size / 2);
  lv_obj_set_style_bg_opa(o, lit ? LV_OPA_COVER : 34, 0);
  lv_obj_add_event_cb(o, drawGlyph, LV_EVENT_DRAW_MAIN_END,
                      (void*)(uintptr_t)((uint32_t)icon | (lit ? 0x100u : 0u)));
  return o;
}

enum Toggle { BLUETOOTH, WIFI_, QUIET, VIBRATE, LIGHTS, TORCH, SAVER, SCREEN_OFF, SCREENSHOT };

static void onToggle(lv_event_t* e) {
  switch ((int)(intptr_t)lv_event_get_user_data(e)) {
    case BLUETOOTH: bleSetOn(!bleOn()); break;
    case WIFI_:
      if (netMode() != NetMode::Off) {
        netOff();
      } else if (netSaved().length()) {
        netAuto();  // join whichever remembered network is near
        toast("Wi-Fi", "Looking for your networks", SIGNAL);
      } else {
        quickClose();
        openPage(WIFI);
        return;
      }
      break;
    case QUIET: cfg.quiet = !cfg.quiet; break;
    case VIBRATE:
      cfg.buzz = cfg.buzz ? 0 : 2;
      if (cfg.buzz) fxBuzz(60);
      break;
    case LIGHTS: cfg.lights = cfg.lights ? 0 : 1; break;
    case SAVER: cfg.power = saving() ? 0 : 2; break;
    case TORCH:
      torch = box(lv_layer_top(), 0, 0, 320, 240, BRIGHT, 0);
      lv_obj_set_clickable(torch, true);
      lv_obj_add_event_cb(torch, onTorchTap, LV_EVENT_CLICKED, nullptr);
      fxLight(BRIGHT, 60000);
      M5.Display.setBrightness(255);
      return;
    case SCREEN_OFF:
      quickClose();
      uiButton(2, true);
      return;
    case SCREENSHOT:
      quickClose();
      st.shotAt = (millis() + 450) | 1;  // after the panel has gone, so it is not in the picture
      return;
  }
  settingsSave();
  M5.Display.setBrightness(screenBrightness());
  refill = true;
}

static void onOpenWifi(lv_event_t*) {
  quickClose();
  openPage(WIFI);
}
static void onOpenDevices(lv_event_t*) {
  quickClose();
  showDevices();
}
static void onOpenPlayer(lv_event_t*) {
  quickClose();
  openPage(REMOTE);
}
static void onMedia(lv_event_t* e) {
  if (mediaKnown()) mediaStarted();  // the card's buttons act on the device the card shows
  bleMedia((uint16_t)(intptr_t)lv_event_get_user_data(e));
}

static void pill(int y, Icon icon, bool lit, const char* title, const String& status, Toggle what,
                 lv_event_cb_t open) {
  lv_obj_t* p = glass(8, y, 150, 50, 25);
  pressable(p, open);
  lv_obj_t* o = orb(p, 6, 6, 36, icon, lit);
  lv_obj_set_ext_click_area(o, 6);
  pressable(o, onToggle, what);
  label(p, title, &owlyFont14, BRIGHT, 49, 8, 94);
  lv_obj_set_style_text_opa(label(p, status, &owlyFont12, BRIGHT, 49, 26, 94), 170, 0);
}

static void mediaKey(lv_obj_t* card, int x, const char* symbol, uint16_t usage) {
  lv_obj_t* b = box(card, x, 62, 42, 34, BRIGHT, 17);
  lv_obj_set_style_bg_opa(b, 0, 0);
  lv_obj_center(label(b, symbol, &owlyFont20, BRIGHT, 0, 0));
  pressable(b, onMedia, usage);
}

static void player() {
  lv_obj_t* c = glass(166, 8, 146, 104, 24);
  pressable(c, onOpenPlayer);
  bool known = mediaKnown();
  equalizer(c, 14, 10, 18, 14, known ? SIGNAL : BRIGHT, mediaPlaying());
  String device = mediaSource();
  if (!known)  // say where the buttons go, not "nothing is playing": a Mac or PC cannot tell us
    for (auto& d : st.devices)
      if (d.used && d.conn == st.target) device = d.name;
  lv_obj_set_style_text_opa(label(c, device, &owlyFont12, BRIGHT, 40, 10, 92), 150, 0);
  marquee(label(c, known ? np.title : String("Media"), &owlyFont14, BRIGHT, 14, 28, 118));
  lv_obj_set_style_text_opa(label(c, known ? (np.artist.length() ? np.artist : np.app) : String("Play and skip"),
                                  &owlyFont12, BRIGHT, 14, 46, 118),
                            160, 0);
  mediaKey(c, 8, LV_SYMBOL_PREV, 0xB6);
  mediaKey(c, 51, mediaPlaying() ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY, 0xCD);
  mediaKey(c, 94, LV_SYMBOL_NEXT, 0xB5);
}

static void onSlider(lv_event_t* e) {
  lv_obj_t* s = (lv_obj_t*)lv_event_get_target(e);
  uint8_t* value = (uint8_t*)lv_event_get_user_data(e);
  uint8_t step = (lv_slider_get_value(s) + 5) / 10;
  if (step != *value) {
    *value = step;
    M5.Display.setBrightness(screenBrightness());
    if (value == &cfg.sound) fxTone(880, 70);
  }
  if (lv_event_get_code(e) == LV_EVENT_RELEASED) settingsSave();
}

static void slider(int y, uint8_t* value, const char* low, const char* high) {
  lv_obj_t* c = glass(8, y, 304, 30, 15);
  lv_obj_set_style_text_opa(label(c, low, &owlyFont12, BRIGHT, 14, 7), 180, 0);
  label(c, high, &owlyFont16, BRIGHT, 276, 5);
  lv_obj_t* s = lv_slider_create(c);
  lv_obj_set_pos(s, 46, 11);
  lv_obj_set_size(s, 214, 6);
  lv_slider_set_range(s, 0, 30);
  lv_slider_set_value(s, *value * 10, LV_ANIM_OFF);
  lv_obj_set_gesture_bubble(s, false);
  lv_obj_set_ext_click_area(s, 14);
  lv_obj_set_style_bg_color(s, hex(BRIGHT), LV_PART_MAIN);
  lv_obj_set_style_bg_opa(s, 50, LV_PART_MAIN);
  lv_obj_set_style_bg_color(s, hex(BRIGHT), LV_PART_INDICATOR);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_INDICATOR);
  lv_obj_set_style_bg_color(s, hex(BRIGHT), LV_PART_KNOB);
  lv_obj_set_style_bg_opa(s, LV_OPA_COVER, LV_PART_KNOB);
  lv_obj_set_style_pad_all(s, 6, LV_PART_KNOB);
  lv_obj_add_event_cb(s, onSlider, LV_EVENT_VALUE_CHANGED, value);
  lv_obj_add_event_cb(s, onSlider, LV_EVENT_RELEASED, value);
}

// Everything the panel shows, folded into one number: redraw when it changes.
static uint32_t state() {
  uint32_t h = 2166136261u;
  String s = np.title + np.artist + (int)np.playing + (int)netMode() + (int)netOnline() + (int)bleOn();
  for (auto& d : st.devices)
    if (d.used) s += d.name;
  for (char c : s) h = (h ^ (uint8_t)c) * 16777619u;
  return h;
}

static void fill() {
  refill = false;
  seenState = state();
  lv_obj_clean(panel);

  int devices = 0;
  String first;
  for (auto& d : st.devices)
    if (d.used && !devices++) first = d.name;
  NetMode mode = netMode();
  String wifi = mode == NetMode::Hotspot ? netName()
                : netOnline()            ? netName()
                : mode == NetMode::Station ? String("Joining...")
                                           : String("Off");
  String blue = !bleOn() ? String("Off") : !devices ? String("Visible") : devices == 1 ? first : String(devices) + " devices";
  pill(8, Icon::Wifi, mode != NetMode::Off, "Wi-Fi", wifi, WIFI_, onOpenWifi);
  pill(62, Icon::Bluetooth, bleOn(), "Bluetooth", blue, BLUETOOTH, onOpenDevices);
  player();

  const Icon icons[] = {Icon::Bell, Icon::Wave, Icon::Sun, Icon::Torch, Icon::Battery, Icon::Moon, Icon::Camera};
  const bool lit[] = {cfg.quiet, cfg.buzz != 0, cfg.lights != 0, false, saving() != 0, false, false};
  for (int i = 0; i < 7; i++) {
    lv_obj_t* o = orb(panel, 8 + i * 44, 121, 40, icons[i], lit[i]);
    pressable(o, onToggle, QUIET + i);
  }

  slider(170, &cfg.bright, LV_SYMBOL_EYE_OPEN, LV_SYMBOL_EYE_OPEN);
  slider(205, &cfg.sound, LV_SYMBOL_MUTE, LV_SYMBOL_VOLUME_MAX);
}

static void onPanelSwipe(lv_event_t*) {
  if (lv_indev_get_gesture_dir(lv_indev_active()) != LV_DIR_TOP) return;
  lv_indev_wait_release(lv_indev_active());
  quickClose();
}

void quickOpen() {
  if (panel || playModeActive()) return;
  panel = box(lv_layer_top(), 0, -240, 320, 240, 0x0B0B10, 0);
  // the "wallpaper" behind the glass: the theme colour fading into black
  lv_color_t top = lv_color_mix(hex(SIGNAL), hex(0x101018), 120);
  lv_obj_set_style_bg_color(panel, top, 0);
  lv_obj_set_style_bg_grad_color(panel, hex(0x0B0B10), 0);
  lv_obj_set_style_bg_grad_dir(panel, LV_GRAD_DIR_VER, 0);
  lv_obj_set_clickable(panel, true);
  lv_obj_set_gesture_bubble(panel, false);
  lv_obj_add_event_cb(panel, onPanelSwipe, LV_EVENT_GESTURE, nullptr);
  fill();
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, panel);
  lv_anim_set_exec_cb(&a, slideTo);
  lv_anim_set_values(&a, -240, 0);
  lv_anim_set_duration(&a, 220);
  lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
  lv_anim_start(&a);
}

void quickPoll() {
  if (torch) stayAwake();
  if (!panel) return;
  static uint32_t checked = 0;
  if (millis() - checked > 300) {
    checked = millis();
    if (state() != seenState) refill = true;
  }
  if (refill && !M5.Touch.getDetail().isPressed()) fill();  // never pull a button from under a finger
}

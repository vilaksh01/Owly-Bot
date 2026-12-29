// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The shell: display, touch, power, navigation and everything that sits on top of apps.
//
// Navigation works like a phone. Screens form a stack; back is always the left circle, a swipe
// to the right, or the title. The three circles under the screen:
//              left              middle                 right
//   tap        Back              Home (on Home: Apps)   the screen's main action
//   (on Home   Inbox             Apps                   Quiet)
//   hold       Devices           voice note on/off      screen off
//   approval   Deny              Later                  hold to approve
#include "ui/ui.h"
#include "services/screenshot.h"
#include "ui/bubble_view.h"
#include "ui/edge_glow.h"
#include "ui/emoji.h"

#include <M5Unified.h>
#include <lvgl.h>
#include <time.h>

#include <vector>

#include "services/alarms.h"
#include "apps/apps.h"
#include "hal/power.h"
#include "net/net.h"
#include "core/media.h"
#include "ui/quick.h"
#include "apps/focus.h"
#include "net/ble.h"
#include "hal/beat.h"
#include "hal/fx.h"
#include "services/play.h"
#include "services/protocol.h"
#include "hal/recorder.h"
#include "core/sent_rows.h"
#include "core/settings.h"
#include "ui/splash.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/ui_kit.h"
#include "ui/fonts.h"
#include "hal/ota.h"
#include "services/owl.h"
#include "ui/pager.h"
#include "ui/saver.h"
#include "ui/wallpaper.h"
#include "apps/welcome.h"
#include "services/friends.h"

static const uint32_t HOLD_MS = 800, TOAST_MS = 5500;
static const int TOAST_SWIPE = 70;  // how far a banner is dragged before it is cleared
static const App* const APPS_BY_PAGE[PAGE_COUNT] = {&homeApp,  &appsApp,  &inboxApp, &agentsApp,
                                                    &remoteApp, &recorderApp, &filesApp, &petApp,
                                                    &playApp,  &settingsApp, &calcApp,  &focusApp, &scriptsApp, &wifiApp,
                                                    &runnerApp, &clockApp, &todoApp, &notesApp,
                                                    &spendApp, &weatherApp, &cardsApp, &torchApp};

static Page page = HOME;
static Page stack[PAGE_COUNT];
static int depth = 0;
static int pendingPage = -1, pendingDir = 1;  // asked for during a callback, done in uiPoll
static bool rebuild = false;

static bool screenOn = false, swallow = false;
static const uint32_t DOUBLE_TAP_MS = 500;
// "Show it now": the screensaver waits until the finger is up and the key has been drawn, or
// the key would be painted over it. A preview runs on battery too, for a minute at most.
static int previewStyle = 0;
static bool previewing = false, tapOnSaver = false;
static uint32_t lastActivity = 0;
static int brightness = 0;
static uint16_t* capture = nullptr;  // only while taking a screenshot
static uint16_t* slideBuf = nullptr;  // the next screen, drawn off the display
static bool drawingAside = false;
static SentRows sentRows;
static uint16_t *bandOne = nullptr, *bandTwo = nullptr;  // what the library draws into
static uint32_t rowsDrawn = 0, rowsSent = 0;  // for the bench
static bool tracing = false;                   // print what each update of a page costs, and each second of animation
static bool sendingAll = false;                // send rows the panel already has too, to see what leaving them out is worth
static uint32_t secondDrawn = 0, secondSent = 0, secondBusy = 0;
static lv_indev_t* touchInput = nullptr;

static lv_obj_t *callLayer, *updateLayer;
static bool callHidden = false;
static lv_obj_t *sheet, *pairLayer, *typeLayer, *chargeLayer, *codeLayer, *splash, *toastBox, *askLayer;
static void sleepScreen();
static void closePowerMenu();
static void rootPage(Page target);

void stayAwake() { lastActivity = millis(); }
int currentPage() { return page; }
static int rebuildScroll = -1;  // where the next redraw puts the list; -1: where it is now
void rebuildPage(int scroll) {
  rebuild = true;
  rebuildScroll = scroll;
}

// ---------------------------------------------------------------- navigation
static void request(Page target, int direction) {
  pendingPage = target;
  pendingDir = direction;
}

void openPage(Page target) {
  if (target == page) return;
  if (playModeActive()) return;  // a notice must not take the controller away, nor add to where Back goes
  if (target == HOME) {
    depth = 0;
    request(HOME, -1);
    return;
  }
  for (int i = 0; i < depth; i++)  // going somewhere already on the stack goes back to it
    if (stack[i] == target) {
      depth = i;
      request(target, -1);
      return;
    }
  stack[depth++] = page;
  request(target, 1);
}

void goBack() {
  const App* app = APPS_BY_PAGE[page];
  if (app->back && app->back()) {
    fxPage(-1);
    rebuild = true;
    return;
  }
  if (playModeActive()) return;  // Play is left with its own button
  if (page == HOME) return;
  request(depth ? stack[--depth] : HOME, -1);
}

// ---------------------------------------------------------------- power
static int battery = 0;  // copies of the power module's figures, for drawing
static bool plugged = false;

static void readPower() {
  battery = batteryPercent();
  plugged = cableIn();
}

// ---------------------------------------------------------------- header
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
  drawBattery(lv_event_get_layer(e), a.x1, a.y1 + 3, 26, 13, battery, plugged, pal->bg);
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

// Home and the app gallery show the wallpaper; screens full of text stay plain.
static const lv_image_dsc_t* backdrop() {
  return (page == HOME || page == APPS) && !playModeActive() ? wallBackdrop() : nullptr;
}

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
static bool musicInHeader() { return page != HOME && page != REMOTE && mediaPlaying() && !playModeActive(); }

static void header(lv_obj_t* scr) {
  bool home = page == HOME || playModeActive();
  titleLabel = nullptr;
  if (home) {
    clockLabel = label(scr, clockText(), &owlyFont16, pal->text, 12, 4);
  } else {
    backDisc = box(scr, 4, 0, 28, 28, pal->card, LV_RADIUS_CIRCLE);
    lv_obj_center(label(backDisc, LV_SYMBOL_LEFT, &owlyFont16, pal->text, 0, 0));
    titleLabel = label(scr, APPS_BY_PAGE[page]->title, &owlyFont16, pal->text, 40, 5, 110);
  }

  // Bluetooth and battery in one pill; it opens the Devices panel.
  lv_obj_t* pill = headerPill = box(scr, 0, 0, LV_SIZE_CONTENT, 24, pal->bg, 12);
  if (backdrop()) lv_obj_set_style_bg_opa(pill, LV_OPA_TRANSP, 0);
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
  pctLabel = label(pill, String(battery) + "%", &owlyFont12, pal->text, 0, 0);
  if (!home) lv_obj_set_hidden(pctLabel, battery > 20);  // the drawing says enough until it runs low
  batteryIcon = box(pill, 0, 0, 29, 19, pal->bg, 0);
  if (backdrop()) lv_obj_set_style_bg_opa(batteryIcon, LV_OPA_TRANSP, 0);
  lv_obj_add_event_cb(batteryIcon, drawPillBattery, LV_EVENT_DRAW_MAIN_END, nullptr);
  lv_obj_set_ext_click_area(pill, 10);
  pressable(pill, onStatus);
  fitTitle();
}

static void refreshHeader() {
  if (!clockLabel) return;
  String c = clockText(), icons = iconText(), pct = String(battery) + "%";
  if (c != lv_label_get_text(clockLabel)) lv_label_set_text(clockLabel, c.c_str());
  if (icons != lv_label_get_text(iconLabel)) lv_label_set_text(iconLabel, icons.c_str());
  if (pct != lv_label_get_text(pctLabel)) lv_label_set_text(pctLabel, pct.c_str());
  lv_color_t blue = hex(connected() ? pal->text : pal->dim);
  if (!lv_color_eq(lv_obj_get_style_text_color(btLabel, LV_PART_MAIN), blue)) lv_obj_set_style_text_color(btLabel, blue, 0);
  if (titleLabel) lv_obj_set_hidden(pctLabel, battery > 20);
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
  int now = battery * 4 + plugged * 2 + (saving() != 0);
  if (now != shown) {
    shown = now;
    lv_obj_invalidate(batteryIcon);
  }
}

// ---------------------------------------------------------------- screens
static bool animating() { return false; }  // transitions are finished before loop() goes on

// Every frame is only a copy to the display, so this runs far smoother than redrawing would.
static void slide(int direction) {
  const uint32_t lasts = 160;
  uint32_t start = millis();
  M5.Display.startWrite();
  for (float p = 0; p < 1;) {
    p = min(1.0f, (millis() - start + 12) / (float)lasts);
    float eased = 1 - (1 - p) * (1 - p) * (1 - p);
    int shown = max(1, (int)(eased * 320));
    M5.Display.pushImage(direction > 0 ? 320 - shown : shown - 320, 0, 320, 240, (const lgfx::swap565_t*)slideBuf);
    fxBuzzPoll();
  }
  M5.Display.endWrite();
  sentRows.forget();
}

static void onGesture(lv_event_t*) {
  // swipes on an app's screen or the controller belong to them; so does a dragged icon
  if (page == APPRUN || playModeActive() || appsLifting()) return;
  lv_dir_t d = lv_indev_get_gesture_dir(lv_indev_active());
  int startY = M5.Touch.getDetail().base_y;
  // Pulled down from the top (anywhere on Home): the right half is controls, the left notifications.
  bool down = d == LV_DIR_BOTTOM && !playModeActive() && (page == HOME || startY < 96);
  if (down && M5.Touch.getDetail().base_x >= 160) {
    lv_indev_wait_release(lv_indev_active());
    fxPage(1);
    quickOpen();
    return;
  }
  bool pull = down && page != INBOX;
  bool apps = page == HOME && (d == LV_DIR_LEFT || (d == LV_DIR_TOP && startY > 150));
  bool back = d == LV_DIR_RIGHT && page != HOME;
  const App* app = APPS_BY_PAGE[page];
  if (app->swipe && (d == LV_DIR_LEFT || d == LV_DIR_RIGHT) && app->swipe(d == LV_DIR_LEFT ? 1 : -1)) {
    lv_indev_wait_release(lv_indev_active());
    fxPage(d == LV_DIR_LEFT ? 1 : -1);
    rebuild = true;
    return;
  }
  if (!pull && !apps && !back) return;
  lv_indev_wait_release(lv_indev_active());  // a swipe is not also a tap
  if (pull) openPage(INBOX);
  else if (apps) openPage(APPS);
  else goBack();
}

static void populate(lv_obj_t* scr) {
  lv_obj_set_style_bg_color(scr, hex(pal->bg), 0);
  lv_obj_set_scrollable(scr, false);
  if (const lv_image_dsc_t* wall = backdrop()) lv_image_set_src(lv_image_create(scr), wall);
  header(scr);
  uint32_t began = millis();
  APPS_BY_PAGE[page]->build(scr);
  if (millis() - began > 80) Serial.printf("ui: page %d took %u ms to build\n", (int)page, (unsigned)(millis() - began));  // a screen that stalls the lights shows up here
  if (page != HOME && !playModeActive()) {  // laid over the content, so the whole corner is "back"
    lv_obj_t* corner = box(scr, 0, 0, 124, page == APPRUN ? 30 : 40, 0, 0);  // apps start at 30
    lv_obj_set_style_bg_opa(corner, LV_OPA_TRANSP, 0);
    pressable(corner, onTitle);
    for (lv_event_code_t code : {LV_EVENT_PRESSED, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST})
      lv_obj_add_event_cb(corner, onTitleTouch, code, nullptr);
  }
}

// The scrolling child of a screen, so a redraw can keep its position: the one with the most to
// scroll through, as every object is scrollable until it is told otherwise.
static lv_obj_t* scroller(lv_obj_t* scr) {
  lv_obj_t* best = nullptr;
  int32_t most = -1;
  for (uint32_t i = 0; i < lv_obj_get_child_count(scr); i++) {
    lv_obj_t* c = lv_obj_get_child(scr, i);
    if (!lv_obj_is_scrollable(c)) continue;
    int32_t range = lv_obj_get_scroll_top(c) + lv_obj_get_scroll_bottom(c);
    if (range > most) best = c, most = range;
  }
  return best;
}

int pageScroll() {
  lv_obj_t* list = scroller(lv_screen_active());
  return list ? lv_obj_get_scroll_y(list) : 0;
}

static void traceUpdate(const char* how, uint32_t began) {
  uint32_t ready = micros();
  lv_refr_now(nullptr);
  M5.Display.waitDMA();
  uint32_t shown = micros();
  Serial.printf("update: page %d %s, %.1f ms to build, %.1f ms to draw, %u rows drawn, %u sent\n", (int)page, how,
                (ready - began) / 1000.0f, (shown - ready) / 1000.0f, (unsigned)rowsDrawn, (unsigned)rowsSent);
}

// What is around the page is no longer right, so the page cannot just be patched.
static bool frameStale() { return themeStale() || headerMusic != musicInHeader(); }

static void refresh() {
  pagerForget();
  lv_obj_t* scr = lv_screen_active();
  int scroll = rebuildScroll >= 0 ? rebuildScroll : pageScroll();
  rebuildScroll = -1;
  applyTheme();
  lv_obj_clean(scr);
  populate(scr);
  if (scroll <= 0) return;
  lv_obj_update_layout(scr);  // ranges are only known once laid out; before that every child looks the same
  lv_obj_t* list = scroller(scr);
  if (list) lv_obj_scroll_to_y(list, scroll, LV_ANIM_OFF);
}

static void show(Page target, int direction, bool animate = true) {
  pagerForget();
  bool fresh = direction > 0;  // coming from above: apps start at their first view
  if (page == WIFI && target != WIFI) netDoneLooking();  // the radio costs memory and power
  page = target;
  if (fresh && APPS_BY_PAGE[page]->enter) APPS_BY_PAGE[page]->enter();
  if (page == INBOX) st.unread = 0;
  applyTheme();
  lv_obj_t* scr = lv_obj_create(nullptr);
  lv_obj_add_event_cb(scr, onGesture, LV_EVENT_GESTURE, nullptr);
  populate(scr);
  if (animate) fxPage(direction);
  bool sliding = animate && !saving() && slideBuf && screenOn && !paperTheme();
  bool blink = animate && screenOn && paperTheme();
  bool inverted = M5.Display.getInvert();
  if (blink) M5.Display.invertDisplay(!inverted);
  lv_screen_load_anim(scr, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
  if (blink) {
    lv_refr_now(nullptr);
    M5.Display.waitDMA();
    delay(40);
    M5.Display.invertDisplay(inverted);
  }
  if (sliding) {
    drawingAside = true;
    lv_obj_invalidate(scr);
    lv_refr_now(nullptr);
    drawingAside = false;
    slide(direction);
  }
}

static void rootPage(Page target) {  // no animation: at start-up, on sleep and for tests
  depth = 0;
  if (target != HOME) stack[depth++] = HOME;
  pendingPage = -1;
  show(target, 1, false);
}

// ---------------------------------------------------------------- typing
// A keyboard with a real cursor: tap in the text to place it, or use the circles.
static lv_obj_t* typeArea;
static void (*typeDone)(const String&);

static void closeTyping(bool save) {
  if (!typeLayer) return;
  if (save) typeDone(lv_textarea_get_text(typeArea));
  lv_obj_delete_async(typeLayer);
  typeLayer = nullptr;
  fxTap();
  rebuild = true;
}

#define SHIFT_KEY LV_SYMBOL_UP
#define EMOJI_KEY "\xF0\x9F\x99\x82"  // a smiling face: the way to the emoji
static const char* const LOWER[] = {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", "\n",
                                    "a", "s", "d", "f", "g", "h", "j", "k", "l", "\n",
                                    SHIFT_KEY, "z", "x", "c", "v", "b", "n", "m", LV_SYMBOL_BACKSPACE, "\n",
                                    "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const UPPER[] = {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", "\n",
                                    "A", "S", "D", "F", "G", "H", "J", "K", "L", "\n",
                                    SHIFT_KEY, "Z", "X", "C", "V", "B", "N", "M", LV_SYMBOL_BACKSPACE, "\n",
                                    "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const DIGITS[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "\n",
                                     "-", "/", ":", ";", "(", ")", "$", "&", "@", "\n",
                                     "#+=", ".", ",", "?", "!", "'", "\"", "_", LV_SYMBOL_BACKSPACE, "\n",
                                     "abc", "#", "space", "+", LV_SYMBOL_OK, ""};
// Large keys: fewer to a row, in ABC order, for small hands and slow ones.
static const char* const BIG_LOWER[] = {"a", "b", "c", "d", "e", "f", "g", "\n",
                                        "h", "i", "j", "k", "l", "m", "n", "\n",
                                        "o", "p", "q", "r", "s", "t", "u", "\n",
                                        "v", "w", "x", "y", "z", SHIFT_KEY, LV_SYMBOL_BACKSPACE, "\n",
                                        "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const BIG_UPPER[] = {"A", "B", "C", "D", "E", "F", "G", "\n",
                                        "H", "I", "J", "K", "L", "M", "N", "\n",
                                        "O", "P", "Q", "R", "S", "T", "U", "\n",
                                        "V", "W", "X", "Y", "Z", SHIFT_KEY, LV_SYMBOL_BACKSPACE, "\n",
                                        "123", EMOJI_KEY, "space", ".", LV_SYMBOL_OK, ""};
static const char* const* lowerKeys() { return cfg.keypad ? BIG_LOWER : LOWER; }
static const char* const* upperKeys() { return cfg.keypad ? BIG_UPPER : UPPER; }
static const char* const MARKS[] = {"[", "]", "{", "}", "#", "%", "^", "*", "+", "=", "\n",
                                    "_", "\\", "|", "~", "<", ">", "€", "£", "₹", "\n",
                                    "123", ".", ",", "?", "!", "'", "`", "@", LV_SYMBOL_BACKSPACE, "\n",
                                    "abc", "-", "space", "&", LV_SYMBOL_OK, ""};

// When code is being typed there is a row of what code is made of above the letters.
static const char* const CODE_ROW[] = {"(", ")", "=", "\"", "+", "-", ".", "owly.", "\n"};
static bool typingCode = false;
static const char* const* shownKeys = nullptr;  // LOWER, UPPER, DIGITS or MARKS

static void layout(lv_obj_t* keys, const char* const* letters) {
  static const char* joined[64];
  shownKeys = letters;
  bool big = cfg.keypad && (letters == BIG_LOWER || letters == BIG_UPPER);
  lv_obj_set_style_text_font(keys, withEmoji(big ? &lv_font_montserrat_32 : &owlyFont20), LV_PART_ITEMS);
  const char* const* map = letters;
  if (typingCode) {
    int n = 0;
    for (const char* key : CODE_ROW) joined[n++] = key;
    for (int i = 0; *letters[i] && n < 63; i++) joined[n++] = !strcmp(letters[i], EMOJI_KEY) ? "," : letters[i];  // code has no emoji
    joined[n] = "";
    map = joined;
  }
  lv_buttonmatrix_set_map(keys, map);
  int i = 0;
  for (const char* const* k = map; **k; k++) {
    if (!strcmp(*k, "\n")) continue;
    bool back = !strcmp(*k, LV_SYMBOL_BACKSPACE), space = !strcmp(*k, "space");
    bool wide = back || !strcmp(*k, SHIFT_KEY) || !strcmp(*k, "123") || !strcmp(*k, "abc") ||
                !strcmp(*k, "#+=") || !strcmp(*k, LV_SYMBOL_OK) || !strcmp(*k, "owly.");
    int width = space ? 10 : wide && !(big && (back || !strcmp(*k, SHIFT_KEY))) ? 3 : 2;
    int flags = back ? LV_BUTTONMATRIX_CTRL_CHECKED  // held, it repeats
                     : LV_BUTTONMATRIX_CTRL_CLICK_TRIG | LV_BUTTONMATRIX_CTRL_NO_REPEAT |
                           (wide ? LV_BUTTONMATRIX_CTRL_CHECKED : space ? 0 : LV_BUTTONMATRIX_CTRL_POPOVER);
    lv_buttonmatrix_set_button_ctrl(keys, i, (lv_buttonmatrix_ctrl_t)flags);
    lv_buttonmatrix_set_button_width(keys, i, width);
    i++;
  }
}

// Emoji, 8 to a row and 3 rows to a page.
static const int EMOJI_PER_PAGE = 24;
static int emojiPage = 0;
static char emojiKeys[EMOJI_PER_PAGE][5];
static const char* emojiMap[EMOJI_PER_PAGE + 4 + 5];
static void showEmoji(lv_obj_t* keys, int to) {
  int pages = (emojiCount() + EMOJI_PER_PAGE - 1) / EMOJI_PER_PAGE;
  if (pages < 1) return;
  emojiPage = (to + pages) % pages;
  int n = 0;
  for (int i = 0; i < EMOJI_PER_PAGE && emojiPage * EMOJI_PER_PAGE + i < emojiCount(); i++) {
    emojiEncode(emojiAt(emojiPage * EMOJI_PER_PAGE + i), emojiKeys[i]);
    emojiMap[n++] = emojiKeys[i];
    if (i % 8 == 7) emojiMap[n++] = "\n";
  }
  if (n && strcmp(emojiMap[n - 1], "\n")) emojiMap[n++] = "\n";
  for (const char* k : {"abc", LV_SYMBOL_LEFT, LV_SYMBOL_RIGHT, LV_SYMBOL_BACKSPACE, LV_SYMBOL_OK}) emojiMap[n++] = k;
  emojiMap[n] = "";
  layout(keys, emojiMap);
}

static void onKey(lv_event_t* e) {
  lv_obj_t* keys = lv_event_get_target_obj(e);
  uint32_t id = lv_buttonmatrix_get_selected_button(keys);
  if (id == LV_BUTTONMATRIX_BUTTON_NONE) return;
  const char* t = lv_buttonmatrix_get_button_text(keys, id);
  if (!t) return;
  fxTap();
  static bool capital = false;
  if (!strcmp(t, LV_SYMBOL_OK)) return closeTyping(true);
  if (!strcmp(t, LV_SYMBOL_BACKSPACE)) return lv_textarea_delete_char(typeArea);
  if (!strcmp(t, SHIFT_KEY)) {
    capital = shownKeys == lowerKeys();
    return layout(keys, capital ? upperKeys() : lowerKeys());
  }
  if (!strcmp(t, EMOJI_KEY)) return showEmoji(keys, 0);
  if (shownKeys == emojiMap && !strcmp(t, LV_SYMBOL_LEFT)) return showEmoji(keys, emojiPage - 1);
  if (shownKeys == emojiMap && !strcmp(t, LV_SYMBOL_RIGHT)) return showEmoji(keys, emojiPage + 1);
  if (!strcmp(t, "123")) return layout(keys, DIGITS);
  if (!strcmp(t, "#+=")) return layout(keys, MARKS);
  if (!strcmp(t, "abc")) return layout(keys, lowerKeys());
  bool wasUpper = shownKeys == upperKeys();
  lv_textarea_add_text(typeArea, !strcmp(t, "space") ? " " : t);
  if (wasUpper) layout(keys, lowerKeys());  // one capital, as on a phone
}

static void onTypingClose(lv_event_t*) { closeTyping(false); }

void typeText(const char* title, const String& initial, int limit, void (*done)(const String&), bool code) {
  if (typeLayer) return;
  typeDone = done;
  typingCode = code;
  typeLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(typeLayer, true);
  typeArea = lv_textarea_create(typeLayer);
  lv_textarea_set_one_line(typeArea, true);
  lv_obj_set_pos(typeArea, 38, 3);
  lv_obj_set_size(typeArea, 278, 40);
  lv_obj_set_style_text_font(typeArea, withEmoji(&owlyFont16), 0);
  lv_textarea_set_max_length(typeArea, limit);
  lv_textarea_set_placeholder_text(typeArea, title);
  lv_textarea_set_text(typeArea, initial.c_str());
  lv_obj_add_state(typeArea, LV_STATE_FOCUSED);  // shows the cursor
  backBar(typeLayer, "", onTypingClose, 9);  // the arrow every screen has, to leave without saving

  lv_obj_t* keys = lv_buttonmatrix_create(typeLayer);
  lv_obj_remove_style_all(keys);
  lv_obj_set_pos(keys, 0, 46);
  lv_obj_set_size(keys, 320, 194);
  lv_obj_set_style_pad_all(keys, 2, 0);
  lv_obj_set_style_pad_gap(keys, 3, 0);
  lv_obj_set_style_text_font(keys, withEmoji(&owlyFont20), LV_PART_ITEMS);
  lv_obj_set_style_text_color(keys, hex(pal->text), LV_PART_ITEMS);
  lv_obj_set_style_bg_opa(keys, LV_OPA_COVER, LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keys, hex(pal->raised), LV_PART_ITEMS);
  lv_obj_set_style_bg_color(keys, hex(pal->card), LV_PART_ITEMS | LV_STATE_CHECKED);
  lv_obj_set_style_bg_color(keys, hex(SIGNAL), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_text_color(keys, hex(PAPER), LV_PART_ITEMS | LV_STATE_PRESSED);
  lv_obj_set_style_radius(keys, 8, LV_PART_ITEMS);
  layout(keys, lowerKeys());
  lv_obj_add_event_cb(keys, onKey, LV_EVENT_VALUE_CHANGED, nullptr);
}

// ---------------------------------------------------------------- pairing and devices
static bool sheetStale = false;

static void closePairing() {
  if (!pairLayer) return;
  lv_obj_delete_async(pairLayer);
  pairLayer = nullptr;
  blePairing(false);
  rebuild = true;
}
static void onPairDone(lv_event_t*) { closePairing(); }

void showPairing() {
  if (playModeActive()) return;
  bleAcceptAll();
  if (pairLayer) return;
  blePairing(true);
  pairLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(pairLayer, true);
  label(pairLayer, LV_SYMBOL_BLUETOOTH "  Pair a device", &owlyFont20, pal->text, 16, 14);
  label(pairLayer, bleFull() ? "Disconnect a device first" : "Choose in Bluetooth settings", &owlyFont14,
        pal->dim, 16, 58);
  if (!bleFull()) label(pairLayer, bleName(), &lv_font_montserrat_48, pal->accent, 16, 100);
  pressable(button(pairLayer, "Done", 8, BOTTOM - KEY_H, 304, KEY_H, pal->raised, pal->text), onPairDone);
}

static void closeSheet() {
  if (!sheet) return;
  lv_obj_delete_async(sheet);
  sheet = nullptr;
  rebuild = true;
}

static void onCloseSheet(lv_event_t*) { closeSheet(); }
static void onPairNew(lv_event_t*) { showPairing(); }
static void onDisconnectAll(lv_event_t*) {
  bleDisconnectAll();
  sheetStale = true;
}
static void onSheetDrop(lv_event_t* e) {
  bleDisconnect((uint16_t)(intptr_t)lv_event_get_user_data(e), false);
  sheetStale = true;
}
static void onControl(lv_event_t* e) {
  st.target = (uint16_t)(intptr_t)lv_event_get_user_data(e);
  closeSheet();
  openPage(REMOTE);
}
static void onAllow(lv_event_t* e) {
  bleAllow((int)(intptr_t)lv_event_get_user_data(e));
  sheetStale = true;
}

static lv_obj_t* sheetRow(lv_obj_t* rows, const String& name, const String& kind, uint32_t ink) {
  lv_obj_t* c = card(rows, 52);
  label(c, name, &owlyFont16, ink, 12, 7, 112);
  label(c, kind, &owlyFont12, pal->dim, 12, 30, 112);
  return c;
}

static void fillSheet() {
  sheetStale = false;
  lv_obj_clean(sheet);
  backBar(sheet, "Devices", onCloseSheet);

  lv_obj_t* rows = makeList(sheet, 34, 152);
  int here = 0;
  for (auto& d : st.devices) {
    if (!d.used) continue;
    here++;
    String kind = d.phone ? "messages" : d.bridge ? "agents" : "";
    if (d.media) kind += kind.length() ? " + media" : "media";
    lv_obj_t* c = sheetRow(rows, d.name, "", pal->text);
    signalBars(c, 12, 31, bleRssi(d.conn));
    label(c, kind.length() ? kind : String("connected"), &owlyFont12, pal->dim, 34, 30, 92);
    // A phone is controlled like any computer: its music and volume.
    pressable(button(c, "Control", 130, 5, 112, 42, pal->text, pal->bg), onControl, d.conn);
    lv_obj_t* drop = confirmButton(c, LV_SYMBOL_CLOSE, "Sure?", 248, 5, 50, 42, onSheetDrop, d.conn);
    lv_obj_set_style_bg_color(drop, hex(pal->raised), 0);
  }
  for (int i = 0; i < bleAway(); i++) {
    lv_obj_t* c = sheetRow(rows, bleAwayName(i), "disconnected", pal->dim);
    pressable(button(c, "Reconnect", 186, 5, 112, 42, pal->raised, pal->text), onAllow, i);
  }
  if (!here && !bleAway()) label(card(rows, 52), "Nothing connected", &owlyFont16, pal->dim, 12, 16);

  if (here) confirmButton(sheet, "Disconnect all", "Tap again", 8, 192, 148, 42, onDisconnectAll);
  pressable(button(sheet, LV_SYMBOL_PLUS "  Pair new", here ? 164 : 8, BOTTOM - 42, here ? 148 : 304, 42, pal->accent, PAPER),
            onPairNew);
}

void showDevices() {
  if (sheet || playModeActive()) return;
  sheet = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(sheet, true);
  fillSheet();
}

// ---------------------------------------------------------------- approval
static lv_obj_t *askBar, *askButton, *askHint;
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

// ---------------------------------------------------------------- calls
static uint32_t callOpened = 0;
static int callShown = -1;  // which call and state the screen was built for
static bool callArmed = false;

static void closeCall() {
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

static void openCall() {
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

static void pollCall() {
  if (!st.call.ringing && !st.call.active) {
    closeCall();
    callShown = -1;
    callHidden = false;
    return;
  }
  int now = (int)(st.call.uid * 4) + st.call.ringing * 2 + st.call.active;
  if (now != callShown) {
    // It opens by itself only when ringing, or when you answered from this screen.
    bool was = callLayer != nullptr;
    closeCall();
    callShown = now;
    callHidden = !st.call.ringing && !was;
  }
  static uint32_t rang = 0;
  if (st.call.ringing && !callHidden && millis() - rang > 2600) {
    rang = millis();
    alert(Alert::Strong, GO_GREEN);
  }
  if (callHidden) return closeCall();
  if (!callLayer) {
    uiWake();
    quickClose();
    openCall();
  }
  lv_obj_move_foreground(callLayer);
  stayAwake();
  // A finger or a circle already down when the call arrived must not answer it.
  if (!callArmed) {
    callArmed = millis() - callOpened > 700 && !M5.Touch.getCount();
    return;
  }
  if (M5.BtnA.wasClicked() && st.call.ringing) onDecline(nullptr);
  else if (M5.BtnC.wasClicked() && st.call.ringing) onAccept(nullptr);
  else if (M5.BtnB.wasClicked()) callHidden = true;
}

// ---------------------------------------------------------------- a staged update
static void onInstall(lv_event_t*) { updateInstall(); }
static void onNotNow(lv_event_t*) { updateDiscard(); }

static void pollUpdate() {
  if (updateRepaint()) {
    uiWake();
    lv_obj_invalidate(lv_screen_active());
    lv_obj_invalidate(lv_layer_top());
    if (updateProblem().length()) toast("Update not installed", updateProblem(), SIGNAL);
  }
  if (!updateWaiting()) {
    if (updateLayer) lv_obj_delete(updateLayer);
    updateLayer = nullptr;
    return;
  }
  stayAwake();
  if (updateLayer) return;
  uiWake();
  quickClose();
  updateLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(updateLayer, true);
  iconTile(updateLayer, 128, 24, 64, SIGNAL, Icon::Owl);
  lv_obj_align(label(updateLayer, "Update received", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 100);
  lv_obj_align(label(updateLayer, "Install it only if you sent it", &owlyFont14, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0,
               132);
  pressable(button(updateLayer, "Not now", 10, 176, 146, 54, pal->raised, pal->text), onNotNow);
  pressable(button(updateLayer, "Install", 164, 176, 146, 54, SIGNAL, PAPER), onInstall);
}

static void pollAsk() {
  if (askLayer && (!st.ask.active || st.ask.id != askId)) {
    lv_obj_delete(askLayer);
    askLayer = nullptr;
  }
  if (!st.ask.active) return;
  if (!askLayer) {
    uiWake();
    closeTyping(false);
    openAsk();
  }
  if (callLayer) return;  // the circles belong to the call
  if (!askButton) {       // a question: the middle circle leaves it for the computer
    if (M5.BtnB.wasClicked()) protocolLater();
    return;
  }
  bool down = lv_obj_has_state(askButton, LV_STATE_PRESSED) || M5.BtnC.isPressed();
  if (!down && millis() - st.ask.sinceMs > 1000) armed = true;  // ignore a finger already down
  if (M5.BtnA.wasClicked() && armed) {
    protocolDecide(false);
    return;
  }
  if (M5.BtnB.wasClicked() && armed) {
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

// ---------------------------------------------------------------- alarms and timers ringing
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

static void pollRing() {
  if (!ringing()) {
    if (ringLayer) {
      lv_obj_delete(ringLayer);
      ringLayer = nullptr;
      rebuild = true;
    }
    return;
  }
  lastActivity = millis();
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
  if (swallow || !ringArmed()) return;
  if (M5.BtnB.wasClicked()) ringLater();
  else if (M5.BtnA.wasClicked() || M5.BtnC.wasClicked()) ringStop();
}

// ---------------------------------------------------------------- pairing code
static void pollPasskey() {
  static uint32_t shown = 0;
  uint32_t code = blePasskey();
  if (code == shown) return;
  shown = code;
  if (codeLayer) lv_obj_delete(codeLayer);
  codeLayer = nullptr;
  if (!code) return;
  uiWake();
  codeLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_align(label(codeLayer, LV_SYMBOL_BLUETOOTH "  Pairing code", &owlyFont20, pal->text, 0, 0),
               LV_ALIGN_CENTER, 0, -56);
  lv_obj_align(label(codeLayer, String(code), &lv_font_montserrat_48, pal->accent, 0, 0), LV_ALIGN_CENTER, 0, 0);
}

// ---------------------------------------------------------------- toast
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
    filesShow(String(SCREENSHOTS) + "/" + st.toast.body);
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

static void pollToast() {
  static bool leaving = false;
  // Nothing drops over a screen that wants an answer or your typing. The message is still in Inbox.
  if (askLayer || callLayer || ringLayer || codeLayer || typeLayer || welcomeActive() || friendsShowing()) {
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

// ---------------------------------------------------------------- charging
static uint32_t chargeAt = 0;

static void closeCharge() {
  if (!chargeLayer) return;
  lv_obj_delete_async(chargeLayer);
  chargeLayer = nullptr;
}

static void onCloseCharge(lv_event_t*) { closeCharge(); }

static void drawCharge(lv_event_t* e) {
  float t = min(1.0f, (millis() - chargeAt) / 700.0f);
  t = 1 - (1 - t) * (1 - t);  // ease out
  drawBattery(lv_event_get_layer(e), 82, 62, 150, 68, lroundf(battery * t), true, pal->bg);
}

static void openCharge() {
  closeCharge();
  chargeAt = millis();
  chargeLayer = box(lv_layer_top(), 0, 0, 320, 240, pal->bg, 0);
  lv_obj_set_clickable(chargeLayer, true);
  lv_obj_add_event_cb(chargeLayer, drawCharge, LV_EVENT_DRAW_MAIN_END, nullptr);
  lv_obj_add_event_cb(chargeLayer, onCloseCharge, LV_EVENT_CLICKED, nullptr);
  lv_obj_align(label(chargeLayer, String(battery) + "%", &lv_font_montserrat_48, pal->text, 0, 0),
               LV_ALIGN_TOP_MID, 0, 148);
  lv_obj_align(label(chargeLayer, battery >= 100 ? "Charged" : "Charging", &owlyFont16, GO_GREEN, 0, 0),
               LV_ALIGN_TOP_MID, 0, 206);
}

static void pollPower() {
  bool arrived = powerPoll(screenOn);
  readPower();
  if (arrived && !st.ask.active && !splash) {
    uiWake();
    openCharge();
    fxCharge(battery);
  }
  if (!plugged) closeCharge();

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
    bool watching = saverRunning() || millis() - lastActivity > 5000;
    int mhz = playModeActive() ? 240 : !screenOn || saving() ? 80 : !plugged && watching ? 160 : 240;
    if ((int)getCpuFrequencyMhz() != mhz) setCpuFrequencyMhz(mhz);
  }
  if (!chargeLayer) return;
  if (millis() - chargeAt > 2600 || st.ask.active) closeCharge();
  else if (millis() - chargeAt < 750) lv_obj_invalidate(chargeLayer);
}

// ---------------------------------------------------------------- the power button
// As on a phone: a press turns the screen off or on, holding it offers to switch off.
static lv_obj_t *powerLayer, *powerKnob, *powerHint;
static uint32_t powerAsked = 0, powerDue = 0;
static bool powerRestart = false, locked = false;
static const int KNOB_FROM = 6, KNOB_TO = 222;

static void closePowerMenu() {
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

static void onPowerCancel(lv_event_t*) { closePowerMenu(); }
static void onRestart(lv_event_t*) { startPowerOff(true); }

static void roundChoice(int cx, const char* symbol, const char* name, lv_event_cb_t tapped) {
  lv_obj_t* b = box(powerLayer, cx - 30, 146, 60, 60, 0x2C2C32, LV_RADIUS_CIRCLE);
  lv_obj_center(label(b, symbol, &owlyFont20, PAPER, 0, 0));
  lv_obj_set_ext_click_area(b, 8);
  pressable(b, tapped);
  lv_obj_t* t = label(powerLayer, name, &owlyFont12, PAPER, 0, 0);
  lv_obj_align(t, LV_ALIGN_TOP_MID, cx - 160, 214);
}

static void openPowerMenu() {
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

static void pollPowerButton() {
  bool held = M5.BtnPWR.wasHold(), clicked = M5.BtnPWR.wasClicked();
  if (millis() < 3000) return;  // the press that switched it on
  if (held) {
    openPowerMenu();
  } else if (clicked) {
    if (powerLayer) {
      closePowerMenu();
    } else if (screenOn) {
      fxTap();
      sleepScreen();
      locked = true;  // nothing but this button wakes it, so a pocket cannot
    } else {
      uiWake();
    }
  }
  if (!powerLayer) return;
  lastActivity = millis();
  if (powerDue && (int32_t)(millis() - powerDue) >= 0) {
    powerOffNow(powerRestart);
  } else if (!powerDue && millis() - powerAsked > 15000) {
    closePowerMenu();
  }
}

// ---------------------------------------------------------------- start-up
static uint32_t splashAt = 0;

static void drawSplashNow(lv_event_t* e) { drawSplash(lv_event_get_layer(e), splashAt ? millis() - splashAt : 0); }

static void openSplash() {
  splash = box(lv_layer_top(), 0, 0, 320, 240, 0x000000, 0);
  lv_obj_set_clickable(splash, true);
  lv_obj_add_event_cb(splash, drawSplashNow, LV_EVENT_DRAW_MAIN_END, nullptr);
  splashAt = 0;  // the clock starts with the first frame: setup is still busy now
}

static void pollSplash() {
  if (!splash) return;
  stayAwake();
  if (!splashAt) splashAt = millis() | 1;
  if (millis() - splashAt < SPLASH_MS) {
    lv_obj_invalidate(splash);
  } else {
    lv_obj_delete(splash);
    splash = nullptr;
    lv_obj_invalidate(lv_screen_active());
  }
}

// ---------------------------------------------------------------- display, touch, sleep
static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  int w = a->x2 - a->x1 + 1, h = a->y2 - a->y1 + 1;
  fxBuzzPoll();
  if (paperTheme()) paperPixels((uint16_t*)px, a->x1, a->y1, w, h);
  edgeGlowUnder((const uint16_t*)px, a->x1, a->y1, w, h);
  if (drawingAside) {
    for (int row = 0; row < h; row++)
      memcpy(slideBuf + (a->y1 + row) * 320 + a->x1, (const uint16_t*)px + row * w, w * 2);
    lv_display_flush_ready(d);
    return;
  }
  edgeGlowOver((uint16_t*)px, a->x1, a->y1, w, h);
  if (capture)
    for (int row = 0; row < h; row++) {
      uint16_t* to = capture + (a->y1 + row) * 320 + a->x1;
      const uint16_t* from = (const uint16_t*)px + row * w;
      for (int x = 0; x < w; x++) to[x] = __builtin_bswap16(from[x]);
    }
  // The other buffer may still be on its way, and is drawn into next. Sending would wait for it; skipping must too.
  M5.Display.waitDMA();
  if (sendingAll) sentRows.forget();
  rowsDrawn += h, secondDrawn += h;
  int first, count;
  for (int from = 0; sentRows.next((const uint16_t*)px, a->x1, a->y1, w, h, from, first, count); from = first + count) {
    if (M5.Display.getStartCount() == 0) M5.Display.startWrite();
    M5.Display.pushImageDMA(a->x1, a->y1 + first, w, count, (const lgfx::swap565_t*)px + first * w);
    rowsSent += count, secondSent += count;
  }
  if (lv_display_flush_is_last(d) && M5.Display.getStartCount()) {  // give the bus back: the SD card shares it
    M5.Display.waitDMA();
    M5.Display.endWrite();
  }
  lv_display_flush_ready(d);
}

static void waitFlush(lv_display_t*) { M5.Display.waitDMA(); }

static lv_point_t fakeAt, fakeFrom, fakeTo;
static uint32_t fakeUntil = 0, dragFrom = 0, dragHold = 0;
static const uint32_t DRAG_MS = 350;

void uiDrag(int x1, int y1, int x2, int y2, int holdMs) {  // holdMs: stay put first, as a long press
  uiWake();
  fakeFrom = {x1, y1}, fakeTo = {x2, y2};
  dragHold = holdMs;
  dragFrom = millis() + holdMs;
  fakeUntil = dragFrom + DRAG_MS;
}

void uiTouch(int x, int y, int ms) {
  if (saverRunning()) tapOnSaver = true;  // as for a finger: it ends the saver and presses nothing
  else uiWake();
  dragFrom = dragHold = 0;
  fakeAt = {x, y};
  fakeUntil = millis() + ms;
}

// What the library was last told. A tap is only handled once it has been told of the release.
static bool touchHeld = false;

static void readTouchPoint(lv_indev_data_t* data);
static void readTouch(lv_indev_t*, lv_indev_data_t* data) {
  readTouchPoint(data);
  touchHeld = data->state == LV_INDEV_STATE_PRESSED;
}

static void readTouchPoint(lv_indev_data_t* data) {
  if (fakeUntil && (int32_t)(fakeUntil - millis()) > 0) {
    if (dragFrom) {
      int done = constrain((int)(millis() - dragFrom), 0, (int)DRAG_MS);
      fakeAt.x = fakeFrom.x + (fakeTo.x - fakeFrom.x) * done / (int)DRAG_MS;
      fakeAt.y = fakeFrom.y + (fakeTo.y - fakeFrom.y) * done / (int)DRAG_MS;
    }
    data->point = fakeAt;
    data->state = LV_INDEV_STATE_PRESSED;
    return;
  }
  auto t = M5.Touch.getDetail();
  bool down = M5.Touch.getCount() && t.y < 240;
  data->state = down && !swallow ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
  if (down) {
    data->point.x = t.x;
    data->point.y = t.y;
  }
}

static uint32_t tickMs() { return millis(); }

static uint32_t sleptAt = 0;

// ---------------------------------------------------------------- screensaver

static void endSaver() {
  if (!saverRunning()) return;
  saverStop();
  sentRows.forget();
  Serial.println("saver: ended");
  if (!previewing) brightness = 0;  // fades back up; a preview just goes back where it came from
  previewing = false;
  rebuild = true;
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
}

// Rather than going dark, when there is power to spare.
static bool saverWanted() {
  return cfg.saver && saving() < 2 && (plugged || cfg.saverAlways) && !playModeActive() && !powerLayer &&
         !callLayer && !updateLayer && !typeLayer && !recActive() &&
         !welcomeActive() && !friendsShowing();
}

static void startSaver(int style) {
  quickClose();
  closeSheet();
  closeCharge();
  edgeGlowDrop();
  saverStart(style);
  if (!saverRunning()) return Serial.printf("saver: %d did not start\n", style), void();
  Serial.printf("saver: %d running\n", style);
  // On battery it runs dimmer.
  M5.Display.setBrightness(brightness = min<int>(screenBrightness(), plugged ? 90 : 50));
}

// True while a screensaver has the screen. A touch, or anything that wants you, ends it.
static bool pollSaver(bool pressed) {
  if (!saverRunning()) return false;
  bool news = st.ask.active || st.call.ringing || ringing() || blePasskey() || (st.toast.atMs && st.toast.atMs != toastSeen);
  if (pressed || news) {
    endSaver();
    swallow = pressed;  // the touch that ends it does nothing else
    lastActivity = millis();
    return false;
  }
  // Unplugged, the screen goes off unless you asked for this on battery too; very low, always.
  if (previewing && millis() - lastActivity > 60000) previewing = false;
  if (!previewing && ((!plugged && !cfg.saverAlways) || saving() == 2)) {
    sleepScreen();
    return true;
  }
  saverTick(millis());
  return true;
}

void uiWake() {
  lastActivity = millis();
  endSaver();
  if (screenOn) return;
  screenOn = true;
  locked = false;
  if (sleptAt && millis() - sleptAt > 5 * 60000 && page != HOME && !playModeActive()) rootPage(HOME);
  setCpuFrequencyMhz(saving() ? 80 : 240);
  M5.Display.wakeup();
  sentRows.forget();
  brightness = 0;
  st.dirty = true;
  lv_obj_invalidate(lv_screen_active());
}

static void sleepScreen() {
  if (!screenOn) return;
  endSaver();
  quickClose();
  M5.Display.setBrightness(0);
  M5.Display.sleep();
  screenOn = false;
  edgeGlowDrop();
  closeSheet();
  closeCharge();
  closePowerMenu();
  sleptAt = millis();
  setCpuFrequencyMhz(80);  // enough for Bluetooth and recording
}

bool uiScreenOn() { return screenOn; }

// The screen and touch, ready for drawing. Called first by the start-up animation, which plays
// before anything slow (the card, Bluetooth) is begun, and again by uiBegin().
static void startGraphics() {
  static bool started = false;
  if (started) return;
  started = true;
  lv_init();
  lv_tick_set_cb(tickMs);
  lv_display_t* d = lv_display_create(320, 240);
  lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565_SWAPPED);
  lv_display_set_flush_cb(d, flush);
  const size_t bytes = 320 * 24 * 2;  // internal RAM is what Wi-Fi is short of
  void* one = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  void* two = heap_caps_malloc(bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  if (!one) {  // nothing can be drawn: start again rather than crash on the first frame
    Serial.println("no memory for the screen");
    ESP.restart();
  }
  bandOne = (uint16_t*)one, bandTwo = (uint16_t*)two;
  lv_display_set_buffers(d, one, two, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);  // a missing second is allowed
  lv_display_set_flush_wait_cb(d, waitFlush);
  slideBuf = (uint16_t*)ps_malloc(320 * 240 * 2);
  edgeGlowBegin();
  lv_indev_t* touch = lv_indev_create();
  touchInput = touch;
  lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
  lv_indev_set_read_cb(touch, readTouch);
  lv_indev_set_long_press_time(touch, 500);
  lv_timer_set_period(lv_indev_get_read_timer(touch), 10);  // touch is read more often than drawn
}

void uiBootSplash() {
  startGraphics();
  M5.Display.setBrightness(brightness = screenBrightness());
  openSplash();
  splashAt = millis() | 1;
  while (millis() - splashAt < SPLASH_MS) {
    lv_obj_invalidate(splash);
    lv_timer_handler();
    delay(5);
  }
  lv_obj_delete(splash);  // the last picture stays on the glass until Home is ready
  splash = nullptr;
}

void uiBegin() {
  startGraphics();
  readPower();
  page = playModeActive() ? PLAY : HOME;
  if (APPS_BY_PAGE[page]->enter) APPS_BY_PAGE[page]->enter();
  show(page, -1, false);
  uiWake();
  brightness = screenBrightness();  // already lit by the start-up animation: no dip and fade-in
}

void uiShowPage(int target) {
  uiWake();
  endSaver();
  quickClose();  // the test commands go straight to a clean screen
  closeSheet();
  closePairing();
  closeCharge();
  rootPage((Page)constrain(target, 0, PAGE_COUNT - 1));
}

// ---------------------------------------------------------------- the circles
void toggleQuiet() {
  cfg.quiet = !cfg.quiet;
  settingsSave();
  toast(cfg.quiet ? "Do Not Disturb on" : "Do Not Disturb off",
        cfg.quiet ? "Urgent alerts only" : "Sound and vibration on", SIGNAL);
  rebuild = true;
}

static void toggleVoiceNote() {
  if (recActive()) {
    recStop();
    toast("Voice note saved", "In Recorder", SIGNAL);
  } else if (!recStart()) {
    toast("Could not record", recError(), SIGNAL);
  }
  rebuild = true;
}

// The circles while a panel is on top mean what they always mean: left is Back, middle is
// Home, right is the screen's main action (on Devices, "Pair new"). True if a panel had it.
static bool panelKey(int which) {
  if (!sheet && !pairLayer && !chargeLayer && !quickShowing()) {
    if (friendsShowing()) return friendsKey(which), true;
    if (welcomeActive()) return welcomeKey(which), true;
    return false;
  }
  if (which == 1) {  // Home: put everything away and go there
    quickClose();
    closeCharge();
    if (pairLayer) closePairing();
    closeSheet();
    if (page != HOME) openPage(HOME);
  } else if (quickShowing()) {
    quickClose();
  } else if (chargeLayer) {
    closeCharge();
  } else if (pairLayer) {
    closePairing();
  } else if (which == 2) {
    showPairing();
  } else {
    closeSheet();
  }
  return true;
}

static bool panelButtons() {
  if (!sheet && !pairLayer && !chargeLayer && !quickShowing() && !friendsShowing() && !welcomeActive()) return false;
  m5::Button_Class* circles[] = {&M5.BtnA, &M5.BtnB, &M5.BtnC};
  for (int i = 0; i < 3; i++)
    if (circles[i]->wasClicked()) {
      fxTap();
      panelKey(i);
      break;
    }
  return true;
}

void uiButton(int which, bool held) {
  if (st.ask.active) return;  // handled by pollAsk
  uiWake();
  const App* app = APPS_BY_PAGE[page];
  if (!held && !playModeActive() && panelKey(which)) return;
  if (playModeActive()) {  // the circles are the game's buttons; see apps/play.cpp
    if (!held && app->action && which == 2) app->action();
  } else if (held) {
    if (which == 0) showDevices();
    else if (which == 1) toggleVoiceNote();
    else sleepScreen();
  } else if (which == 1) {
    openPage(page == HOME ? APPS : HOME);
  } else if (which == 0) {
    if (page == HOME) openPage(INBOX);
    else goBack();
  } else if (app->action) {
    app->action();
  }
}

// ---------------------------------------------------------------- loop
// ---- paging under the finger (ui/pager.h) ----
static bool pagerTouch(int* x) {
  M5.update();
  lv_indev_data_t at = {};
  readTouchPoint(&at);
  if (at.state != LV_INDEV_STATE_PRESSED) return false;
  *x = at.point.x;
  return true;
}
static bool pagerTurn(int direction) {
  if (!APPS_BY_PAGE[page]->swipe(direction)) return false;
  refresh();
  return true;
}
static void pagerDraw(uint16_t* into) {
  uint16_t* usual = slideBuf;
  slideBuf = into;
  drawingAside = true;
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
  drawingAside = false;
  slideBuf = usual;
}

static const PagerHooks PAGER = {pagerTouch, pagerTurn, pagerDraw};
static bool pagerAllowed() {
  return APPS_BY_PAGE[page]->paged && APPS_BY_PAGE[page]->paged() && slideBuf && screenOn && !saving() && !paperTheme() &&
         !lv_obj_get_child_count(lv_layer_top());
}

// Takes a touch over once it is clearly a sideways drag on a screen made of pages.
static void pollPager() {
  static bool down = false, watching = false;
  static lv_point_t from;
  lv_indev_data_t at = {};
  readTouchPoint(&at);
  bool pressed = at.state == LV_INDEV_STATE_PRESSED;
  int end = APPS_BY_PAGE[page]->pageEnd ? APPS_BY_PAGE[page]->pageEnd : 224;
  if (pressed && !down) {
    from = at.point;
    watching = pagerAllowed() && from.y >= 30 && from.y < end;
  }
  down = pressed;
  if (appsLifting()) watching = false;  // a dragged icon is not a page turn
  if (!pressed || !watching) return;
  int dx = at.point.x - from.x, dy = at.point.y - from.y;
  if (abs(dy) > 24) watching = false;  // that is a swipe up or down
  if (!watching || abs(dx) < 14 || abs(dx) < 2 * abs(dy)) return;
  watching = false;
  int top = APPS_BY_PAGE[page]->pageTop ? APPS_BY_PAGE[page]->pageTop : 30;
  int result = pagerRun(PAGER, from.x, dx < 0 ? 1 : -1, top, end - top);
  sentRows.forget();
  if (!result) return;  // no page that way: it stays an ordinary swipe
  lv_indev_wait_release(touchInput);  // the drag is not also a tap
  if (result > 0) fxPage(dx < 0 ? 1 : -1);
  lastActivity = millis();
  rebuild = true;
  down = false;
}

// The ring of light. A battery saver turns it off, as does "Lights with screen on". An agent at work and a song
// show only on their own pages: they can take all day.
static void pollEdge() {
  edge::Hues hues;
  uint32_t since;
  edge::Look look = fxEdge(hues, since);
  bool here = look == edge::Look::Work ? page == AGENTS : look != edge::Look::Music || page == REMOTE;
  bool allowed = here && !saving() && cfg.glow != 2 && !paperTheme() && !splash && page != APPRUN && !playModeActive();
  if (edgeGlowPoll(millis(), allowed, plugged)) sentRows.forget();
}

void uiPoll() {
  uint32_t now = millis();
  // A tap sent over USB counts as a finger: nothing is redrawn under it either way.
  bool touching = M5.Touch.getCount() || (fakeUntil && (int32_t)(fakeUntil - now) > 0);
  bool pressed = M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnC.wasPressed() ||
                 M5.Touch.getDetail().wasPressed() || tapOnSaver;
  tapOnSaver = false;
  pollPowerButton();
  if (pressed && !screenOn) {
    // Asleep by itself: one touch wakes it. Put to sleep with the side button, so that a pocket
    // cannot wake it: two touches in quick succession do.
    static uint32_t lastTouch = 0;
    bool twice = lastTouch && now - lastTouch < DOUBLE_TAP_MS;
    lastTouch = now;
    if (!locked || twice) {
      lastTouch = 0;
      uiWake();
      swallow = true;
    }
  }
  if (touching && !swallow) lastActivity = now, owlTouched();
  if (screenOn) owlPoll();

  bool anyRunning = false, anyWaiting = st.ask.active;
  for (auto& s : st.sessions) {
    anyRunning |= s.used && s.state == "running";
    anyWaiting |= s.used && s.state == "waiting";
  }
  // Music outranks "working": an agent running all day must not stop the lights dancing. An agent that
  // needs you comes first, but a flag left standing for half a minute steps aside.
  static uint32_t waitingSince = 0;
  waitingSince = anyWaiting ? (waitingSince ? waitingSince : now | 1) : 0;
  bool music = cfg.vibes && mediaPlaying();
  bool needsYou = st.ask.active || (anyWaiting && (!music || now - waitingSince < 30000));
  fxAmbient(needsYou                             ? Ambient::Waiting
            : recActive()                        ? Ambient::Recording
            : focusRunning()                     ? Ambient::Focus
            : !plugged && battery <= 15          ? Ambient::LowBattery
            : music                              ? Ambient::Music
            : anyRunning && screenOn             ? Ambient::Working
            : st.unread && !screenOn && !cfg.quiet ? Ambient::Unread
                                                 : Ambient::None);
  pollPower();
  // ahead of the screensaver, which a run from the browser has to end
  if (st.openApp.length() && !splash) {
    uiWake();
    runnerOpen(st.openApp);
    st.openApp = "";
  }
  if (pollSaver(pressed)) return;
  pollSplash();
  runnerPoll(screenOn && !callLayer && !askLayer && !updateLayer);
  pollPasskey();
  pollCall();
  pollRing();
  pollAsk();
  pollUpdate();
  pollToast();
  if (st.ask.active || codeLayer) lastActivity = now;  // stay lit while a decision is pending

  if (!screenOn) return;
  quickPoll();
  if (st.ask.active && quickShowing()) quickClose();  // a question for you comes first

  if (powerLayer) {  // the circles leave the power screen
    if (!swallow && !powerDue && (M5.BtnA.wasClicked() || M5.BtnB.wasClicked() || M5.BtnC.wasClicked()))
      closePowerMenu();
  } else if (callLayer || ringLayer) {
    // handled by pollCall and pollRing
  } else if (typeLayer && !swallow) {
    if (M5.BtnA.wasClicked()) lv_textarea_cursor_left(typeArea);
    if (M5.BtnC.wasClicked()) lv_textarea_cursor_right(typeArea);
    if (M5.BtnB.wasClicked()) closeTyping(true);
  } else if (!st.ask.active && !swallow && !panelButtons() && !playModeActive()) {
    m5::Button_Class* circles[] = {&M5.BtnA, &M5.BtnB, &M5.BtnC};
    for (int i = 0; i < 3; i++) {
      if (circles[i]->wasClicked()) {
        fxTap();
        uiButton(i, false);
      } else if (circles[i]->wasHold()) {
        fxTap();
        uiButton(i, true);
      }
    }
    if (!screenOn) return;
  }
  // Cleared after the buttons are read, so the waking tap's release is ignored too.
  if (swallow && !touching && !M5.BtnA.wasReleased() && !M5.BtnB.wasReleased() && !M5.BtnC.wasReleased())
    swallow = false;

  static uint32_t lastDevices = 0;
  uint32_t devices = 1 + bleAway() * 7;  // a fingerprint of who is connected
  for (auto& d : st.devices)
    if (d.used) devices = devices * 31 + d.conn * 8 + d.media * 4 + d.bridge * 2 + d.phone + d.name.length() * 64;
  if (devices != lastDevices) {
    lastDevices = devices;
    rebuild = true;
    sheetStale = true;
  }
  if (sheet && sheetStale) fillSheet();
  if (pairLayer || typeLayer || chargeLayer) lastActivity = now;

  // Redrawing while a finger is down, or before the release has been handled, would delete the
  // thing being tapped: with an agent sending news every second, taps would go missing.
  bool busy = touching || touchHeld || animating() || bubblesMoving();
  if (pendingPage >= 0 && !animating()) {
    show((Page)pendingPage, pendingDir);
    pendingPage = -1;
    rebuild = false;
    busy = true;
  }
  static uint32_t lastSecond = 0, lastMinute = 0;
  if (now - lastMinute > 30000) {  // countdowns, "5m ago", auto theme
    lastMinute = now;
    st.dirty = true;
  }
  // The controller screen is pressed and held, so it must hear its app while fingers are down.
  if ((!busy || (playModeActive() && !animating())) && !splash && APPS_BY_PAGE[page]->tick) APPS_BY_PAGE[page]->tick(now);
  if (now - lastSecond > 500) {
    lastSecond = now;
    refreshHeader();
  }
  if (!busy) {
    if (rebuild || (st.dirty && APPS_BY_PAGE[page]->live)) {
      if (tracing) lv_refr_now(nullptr), M5.Display.waitDMA();  // what was already waiting is not this update's
      uint32_t t = micros();
      rowsDrawn = rowsSent = 0;
      bool patched = !rebuild && !frameStale() && APPS_BY_PAGE[page]->update && APPS_BY_PAGE[page]->update();
      if (patched) pagerForget(), refreshHeader();
      else refresh();
      rebuild = false;
      if (tracing) traceUpdate(patched ? "patched" : "rebuilt", t);
    } else if (st.dirty) {
      refreshHeader();
    }
    st.dirty = false;
  }

  // dim for the last few seconds, so going dark is never a surprise
  int light = screenBrightness();
  if (!powerLayer && screenTimeoutMs() >= 10000 && millis() - lastActivity > screenTimeoutMs() - 4000)
    light = max(1, light / 3);
  if (brightness > light) M5.Display.setBrightness(brightness = light);
  if (brightness < light) {  // fade in on wake
    brightness = min<int>(light, brightness + 20);
    M5.Display.setBrightness(brightness);
  }
  pollPager();
  uint32_t handled = micros();
  lv_timer_handler();
  secondBusy += micros() - handled;
  static uint32_t second = 0;
  if (now - second >= 1000) {
    if (tracing && secondDrawn)
      Serial.printf("second: page %d, %u rows drawn, %u sent, %u ms busy\n", (int)page, (unsigned)secondDrawn,
                    (unsigned)secondSent, (unsigned)(secondBusy / 1000));
    second = now, secondDrawn = secondSent = secondBusy = 0;
  }
  // The apps as bubbles go straight to the panel, unless something lies over them or changes what is sent.
  bool plain = !paperTheme() && !edgeGlowing() && !capture && !lv_obj_get_child_count(lv_layer_top());
  bubblesPoll(plain ? bandOne : nullptr, bandTwo);
  pollEdge();
  if (!pagerPrepared() && !touching && pagerAllowed() && millis() - lastActivity > 300) {
    lv_refr_now(nullptr);  // anything pending reaches the panel before drawing moves aside
    pagerPrepare(PAGER);
  }

  if (previewStyle && !touchHeld) {
    lv_refr_now(nullptr);  // the key, let go, is on the panel before the screensaver takes it
    startSaver(previewStyle);
    previewing = saverRunning();
    previewStyle = 0;
    return;
  }
  if (!st.ask.active && !codeLayer && millis() - lastActivity > screenTimeoutMs()) {
    if (saverWanted()) startSaver(cfg.saver);
    else sleepScreen();
  }
}

void uiShowSaver(int style) {
  uiWake();
  previewStyle = style;
}

// ---------------------------------------------------------------- tests over USB
void uiShowPowerMenu() { openPowerMenu(); }
void uiShowKeyboard() {
  uiWake();
  typeText("Try the keyboard", "", 60, [](const String&) {});
}

void uiShowPanel() {
  uiWake();
  quickOpen();
}

void uiShowCharge() {
  uiWake();
  readPower();
  openCharge();
  fxCharge(battery);
}

void uiShowDevices() {
  uiWake();
  showDevices();
}

void uiShowSplash() {
  uiWake();
  if (!splash) openSplash();
}

void uiPanelDrawn() { sentRows.forget(); }

// Time to draw and send a whole screen, which is what limits animation speed.
void uiTrace(bool on, bool all) { tracing = on, sendingAll = on && all; }

void uiBench(Stream& out) {
  uiWake();
  setCpuFrequencyMhz(240);
  M5.Display.setBrightness(brightness = screenBrightness());
  uint32_t t = micros();
  for (int i = 0; i < 20; i++) {
    sentRows.forget();
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
  }
  M5.Display.waitDMA();
  float ms = (micros() - t) / 20000.0f;
  auto bus = static_cast<lgfx::Bus_SPI*>(static_cast<lgfx::Panel_Device*>(M5.Display.getPanel())->getBus());
  out.printf("bench: %.1f ms per full screen (%.0f fps), cpu %u MHz, display bus %u MHz\n", ms, 1000 / ms,
             getCpuFrequencyMhz(), (unsigned)(bus->config().freq_write / 1000000));
  fxShowEdge(edge::Look::Work, SIGNAL, 5000);
  uint32_t now = millis();
  t = micros();
  for (int i = 0; i < 20; i++) edgeGlowPoll(now += 100, true, true);
  out.printf("bench: %.1f ms for a frame of the edge light\n", (micros() - t) / 20000.0f);
  fxShowEdge(edge::Look::None, 0);
  edgeGlowPoll(now + 100, false, true);
  sentRows.forget();
  if (!slideBuf) return;
  drawingAside = true;
  t = micros();
  for (int i = 0; i < 20; i++) {
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(nullptr);
  }
  out.printf("bench: %.1f ms of that is drawing\n", (micros() - t) / 20000.0f);
  drawingAside = false;
  // What it takes to open each screen, which is where lag is felt. WIFI would start the radio,
  // PLAY and APPRUN would start something running.
  for (int i = HOME; i < PAGE_COUNT; i++) {
    if (i == WIFI || i == PLAY || i == APPRUN) continue;
    t = micros();
    rootPage((Page)i);
    lv_refr_now(nullptr);
    M5.Display.waitDMA();
    uint32_t opened = (micros() - t) / 1000;
    sentRows.forget();
    t = micros();
    lv_obj_invalidate(lv_screen_active());  // one more full draw: what a scroll or animation costs
    lv_refr_now(nullptr);
    M5.Display.waitDMA();
    uint32_t redrawn = (micros() - t) / 1000;
    uint32_t took[2];
    for (bool all : {true, false}) {  // what a new message or a changed switch costs, sending every row and then not
      if (all) sentRows.forget();
      rowsDrawn = rowsSent = 0;
      t = micros();
      refresh();
      lv_refr_now(nullptr);
      M5.Display.waitDMA();
      took[all] = (micros() - t) / 1000;
    }
    out.printf("bench: %-10s opens in %3u ms, redraws in %3u ms, updates in %3u ms (%3u sending all), %u of %u rows\n",
               APPS_BY_PAGE[i]->title, (unsigned)opened, (unsigned)redrawn, (unsigned)took[0], (unsigned)took[1],
               (unsigned)rowsSent, (unsigned)rowsDrawn);
  }
  rootPage(HOME);
}

// Draws the screen again in memory and compares it with what the panel really shows.
void uiPanelCheck(Stream& out) {
  if (!slideBuf || saverRunning() || page == APPRUN || edgeGlowing())
    return (void)out.println("panel: nothing to compare");
  uint16_t* back = (uint16_t*)ps_malloc(320 * 240 * 2);
  if (!back) return (void)out.println("panel: no memory");
  lv_refr_now(nullptr);
  M5.Display.waitDMA();
  drawingAside = true;
  lv_obj_invalidate(lv_screen_active());
  lv_refr_now(nullptr);
  drawingAside = false;
  M5.Display.readRect(0, 0, 320, 240, (lgfx::swap565_t*)back);
  int wrong = 0, first = -1, last = -1;
  for (int i = 0; i < 320 * 240; i++)
    if (back[i] != slideBuf[i]) wrong++, last = i / 320, first = first < 0 ? last : first;
  out.printf("panel: %d pixels differ, rows %d to %d\n", wrong, first, last);
  free(back);
}

// Writes random blocks at a bus speed and reads them back from the panel's own memory.
void uiBusTest(Stream& out, uint32_t mhz) {
  auto bus = static_cast<lgfx::Bus_SPI*>(static_cast<lgfx::Panel_Device*>(M5.Display.getPanel())->getBus());
  const int w = 320, h = 40, n = w * h;
  uint16_t* sent = (uint16_t*)heap_caps_malloc(n * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
  uint16_t* back = (uint16_t*)ps_malloc(n * 2);
  if (sent && back) {
    auto c = bus->config();
    uint32_t before = c.freq_write;
    c.freq_write = mhz * 1000000;
    bus->config(c);
    uint32_t wrong = 0;
    for (int i = 0; i < 30; i++) {
      esp_fill_random(sent, n * 2);
      int y = (i % 6) * 40;
      M5.Display.startWrite();
      M5.Display.pushImageDMA(0, y, w, h, (const lgfx::swap565_t*)sent);
      M5.Display.waitDMA();
      M5.Display.endWrite();
      M5.Display.readRect(0, y, w, h, (lgfx::swap565_t*)back);
      for (int k = 0; k < n; k++) wrong += sent[k] != back[k];
    }
    c.freq_write = before;
    bus->config(c);
    sentRows.forget();
    out.printf("bustest: %u MHz, %u of %u pixels wrong\n", mhz, wrong, n * 30);
    lv_obj_invalidate(lv_screen_active());
  }
  free(sent);
  free(back);
}

// ---------------------------------------------------------------- layout check
// Walks what is on the screen and names text that does not fit, or lies on other text or a key.
// Sent "audit" over serial; scrolled-away content is left out.
struct Placed {
  lv_obj_t* object;
  lv_area_t at;
  bool text;
};

static bool overlap(lv_area_t* both, const lv_area_t* a, const lv_area_t* b) {
  *both = {max(a->x1, b->x1), max(a->y1, b->y1), min(a->x2, b->x2), min(a->y2, b->y2)};
  return both->x1 <= both->x2 && both->y1 <= both->y2;
}

static bool within(const lv_obj_t* child, const lv_obj_t* parent) {
  for (; child; child = lv_obj_get_parent(child))
    if (child == parent) return true;
  return false;
}

static void gather(lv_obj_t* o, lv_area_t clip, std::vector<Placed>& found, Stream& out, int& problems) {
  if (lv_obj_is_hidden(o)) return;
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  lv_area_t seen;
  if (!overlap(&seen, &a, &clip)) return;
  if (lv_obj_check_type(o, &lv_label_class)) {
    const char* text = lv_label_get_text(o);
    lv_label_long_mode_t mode = lv_label_get_long_mode(o);
    if (!*text) return;
    const lv_font_t* font = lv_obj_get_style_text_font(o, LV_PART_MAIN);
    int wide = lv_area_get_width(&a), needs = textWidth(text, font);
    bool scrolls = mode == LV_LABEL_LONG_MODE_SCROLL || mode == LV_LABEL_LONG_MODE_SCROLL_CIRCULAR;
    bool oneLine = lv_area_get_height(&a) < 2 * lv_font_get_line_height(font);
    size_t length = strlen(text);
    bool dotted = length > 3 && !strcmp(text + length - 3, "...");  // LVGL has already cut it
    if (mode == LV_LABEL_LONG_MODE_DOTS && oneLine && (needs > wide + 1 || dotted)) {
      out.printf("audit short %d,%d %d<%d \"%s\"\n", (int)a.x1, (int)a.y1, wide, needs, text);
      problems++;
    }
    lv_area_t parent;
    lv_obj_get_coords(lv_obj_get_parent(o), &parent);
    if (!scrolls && (a.x1 < parent.x1 || a.x2 > parent.x2 + 1 || a.x1 < clip.x1 || a.x2 > clip.x2 + 1)) {
      out.printf("audit cut %d..%d in %d..%d \"%s\"\n", (int)a.x1, (int)a.x2, (int)parent.x1, (int)parent.x2, text);
      problems++;
    }
    lv_obj_t* bubble = lv_obj_get_parent(o);
    int around = lv_area_get_width(&parent);
    if (oneLine && around < 220 && lv_obj_is_clickable(bubble) && lv_obj_get_style_radius(bubble, LV_PART_MAIN) > 0 &&
        lv_obj_get_style_bg_opa(bubble, LV_PART_MAIN) > 0 && lv_obj_get_child_count(bubble) == 1 && needs > around - 10) {
      out.printf("audit tight %d in %d \"%s\"\n", needs, around, text);
      problems++;
    }
    // What the letters themselves cover, which can be much less than the box.
    lv_area_t ink = seen;
    if (needs < wide) {
      lv_text_align_t align = lv_obj_get_style_text_align(o, LV_PART_MAIN);
      int left = a.x1 + (align == LV_TEXT_ALIGN_CENTER ? (wide - needs) / 2
                         : align == LV_TEXT_ALIGN_RIGHT ? wide - needs : 0);
      ink.x1 = max<int>(seen.x1, left), ink.x2 = min<int>(seen.x2, left + needs - 1);
    }
    ink.y1 += 2, ink.y2 -= 2;  // the line box is taller than the letters
    if (ink.x2 > ink.x1 && ink.y2 > ink.y1) found.push_back({o, ink, true});
    return;
  }
  if (lv_obj_is_clickable(o) && lv_obj_get_style_bg_opa(o, LV_PART_MAIN) > 0) {
    // A key that sticks out sideways is one you can see part of and can hardly press.
    lv_area_t parent = clip;
    if (lv_obj_get_parent(o)) lv_obj_get_coords(lv_obj_get_parent(o), &parent);
    if (a.x1 < max<int>(0, parent.x1) || a.x2 > min<int>(319, parent.x2)) {
      out.printf("audit off %d..%d in %d..%d\n", (int)a.x1, (int)a.x2, (int)parent.x1, (int)parent.x2);
      problems++;
    }
    found.push_back({o, seen, false});
    // A visible key keeps the grid's distance from the edges, unless it scrolls or fills the screen.
    bool scrolls = false;
    for (lv_obj_t* up = lv_obj_get_parent(o); up; up = lv_obj_get_parent(up))
      scrolls |= lv_obj_is_scrollable(up);
    if (!scrolls && lv_area_get_height(&a) < 160 && !lv_color_eq(lv_obj_get_style_bg_color(o, LV_PART_MAIN), hex(pal->bg)) &&
        (a.y2 >= BOTTOM || a.x1 < MARGIN - 2 || a.x2 > 320 - MARGIN + 1)) {
      out.printf("audit edge %d,%d..%d,%d\n", (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2);
      problems++;
    }
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) gather(lv_obj_get_child(o, i), seen, found, out, problems);
}

void uiAudit(Stream& out) {
  uiWake();
  if (st.dirty) refresh(), st.dirty = false;
  int problems = 0;
  lv_area_t whole = {0, 0, 319, 239};
  // What an opaque full-screen layer (such as the pairing sheet) covers is not on screen.
  uint32_t first = 0;
  bool covered = false;
  for (uint32_t i = 0; i < lv_obj_get_child_count(lv_layer_top()); i++) {
    lv_obj_t* layer = lv_obj_get_child(lv_layer_top(), i);
    lv_area_t a;
    lv_obj_get_coords(layer, &a);
    if (!lv_obj_is_hidden(layer) && lv_area_get_width(&a) >= 320 && lv_area_get_height(&a) >= 240 &&
        lv_obj_get_style_bg_opa(layer, LV_PART_MAIN) == LV_OPA_COVER)
      first = i, covered = true;
  }
  for (lv_obj_t* root : {lv_screen_active(), lv_layer_top()}) {
    if (covered && root != lv_layer_top()) continue;
    std::vector<Placed> found;
    lv_obj_update_layout(root);
    if (covered) {
      for (uint32_t i = first; i < lv_obj_get_child_count(root); i++) gather(lv_obj_get_child(root, i), whole, found, out, problems);
    } else {
      gather(root, whole, found, out, problems);
    }
    for (size_t i = 0; i < found.size(); i++) {
      for (size_t j = i + 1; j < found.size(); j++) {
        const Placed &p = found[i], &q = found[j];
        if (!p.text && !q.text) continue;
        if (within(p.object, q.object) || within(q.object, p.object)) continue;
        lv_area_t both;
        if (!overlap(&both, &p.at, &q.at)) continue;
        const Placed &written = p.text ? p : q, &other = p.text ? q : p;
        out.printf("audit over %d,%d %dx%d \"%s\" / \"%s\"\n", (int)both.x1, (int)both.y1,
                   (int)lv_area_get_width(&both), (int)lv_area_get_height(&both), lv_label_get_text(written.object),
                   other.text ? lv_label_get_text(other.object) : "(a key)");
        problems++;
      }
    }
  }
  out.printf("audit done %d page=%d\n", problems, (int)page);
}

// Every word on screen and where it is, so a test can press a key by its name.
static void listTexts(lv_obj_t* o, lv_area_t clip, Stream& out) {
  if (lv_obj_is_hidden(o)) return;
  lv_area_t a, seen;
  lv_obj_get_coords(o, &a);
  if (!overlap(&seen, &a, &clip)) return;
  if (lv_obj_check_type(o, &lv_label_class)) {
    String text = lv_label_get_text(o);
    text.replace('\n', ' ');
    if (text.length())
      out.printf("text %d,%d %s\n", (int)(seen.x1 + seen.x2) / 2, (int)(seen.y1 + seen.y2) / 2, text.c_str());
  }
  for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) listTexts(lv_obj_get_child(o, i), seen, out);
}

void uiTexts(Stream& out) {
  uiWake();
  if (st.dirty) refresh(), st.dirty = false;
  lv_area_t whole = {0, 0, 319, 239};
  for (lv_obj_t* root : {lv_screen_active(), lv_layer_top()}) {
    lv_obj_update_layout(root);
    listTexts(root, whole, out);
  }
  out.println("text end");
}

// An RGB565 copy of the screen.
void uiCapture(uint16_t* copy) {
  if (saverRunning()) {  // it draws on the panel itself, so read the panel back
    M5.Display.readRect(0, 0, 320, 240, (lgfx::rgb565_t*)copy);
    return;
  }
  uiWake();
  M5.Display.setBrightness(brightness = screenBrightness());
  if (st.dirty) refresh(), st.dirty = false;
  capture = copy;
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
  lv_refr_now(nullptr);
  capture = nullptr;
}

// The same over USB, for checking the design without a camera.
void uiScreenshot(Stream& out) {
  uint16_t* copy = (uint16_t*)ps_malloc(320 * 240 * 2);
  if (!copy) return;
  uiCapture(copy);
  out.println("SHOT 153600");
  out.write((const uint8_t*)copy, 320 * 240 * 2);
  out.println();
  free(copy);
}

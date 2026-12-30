// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The shell: navigation, the circles, sleep and the loop. What lies over the pages is in files of its own (ui/shell.h).
//
// Navigation works like a phone. Screens form a stack; back is always the left circle, a swipe
// to the right, or the title. The three circles under the screen:
//              left              middle                 right
//   tap        Back              Home (on Home: Apps)   the screen's main action
//   (on Home   Inbox             Apps                   Quiet)
//   hold       Devices           voice note on/off      screen off
//   approval   Deny              Later                  hold to approve
#include "ui/ui.h"

#include <M5Unified.h>
#include <lvgl.h>

#include "core/media.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "hal/fx.h"
#include "hal/power.h"
#include "hal/recorder.h"
#include "net/ble.h"
#include "net/net.h"
#include "services/alarms.h"
#include "services/friends.h"
#include "services/owl.h"
#include "services/play.h"
#include "ui/bubble_view.h"
#include "ui/display.h"
#include "ui/edge_glow.h"
#include "ui/pager.h"
#include "ui/quick.h"
#include "ui/saver.h"
#include "ui/shell.h"
#include "ui/splash.h"
#include "ui/touch.h"
#include "ui/ui_kit.h"
#include "ui/wallpaper.h"

static Apps apps;  // given by uiBegin()
const Apps& shellApps() { return apps; }
static const App& app(int which) { return *apps.list[which]; }

static Page page = HOME;
static bool appHolding() { return app(page).holding && app(page).holding(); }
static Page stack[PAGE_COUNT];
static int depth = 0;
static int pendingPage = -1, pendingDir = 1;  // asked for during a callback, done in uiPoll

static bool screenOn = false;
static bool locked = false;  // put to sleep with the side button
static const uint32_t DOUBLE_TAP_MS = 500;
// "Show it now": the screensaver waits until the finger is up and the key has been drawn, or
// the key would be painted over it. A preview runs on battery too, for a minute at most.
static int previewStyle = 0;
static bool previewing = false;
static uint32_t lastActivity = 0;
static int brightness = 0;
static uint16_t* slideBuf = nullptr;  // the next screen, drawn off the display
static bool tracing = false;          // print what each update of a page costs, and each second of animation

static lv_obj_t* splash;

void stayAwake() { lastActivity = millis(); }
uint32_t uiIdleMs() { return millis() - lastActivity; }
int currentPage() { return page; }
const char* pageTitle(int which) { return app(which).title; }
uint16_t* pageSideBuffer() { return slideBuf; }
static int rebuildScroll = -1;  // where the next redraw puts the list; -1: where it is now
void rebuildPage(int scroll) {
  st.rebuild = true;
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
  const App& here = app(page);
  if (here.back && here.back()) {
    fxPage(-1);
    st.rebuild = true;
    return;
  }
  if (playModeActive()) return;  // Play is left with its own button
  if (page == HOME) return;
  request(depth ? stack[--depth] : HOME, -1);
}

// ---------------------------------------------------------------- screens

// Home and the app gallery show the wallpaper; screens full of text stay plain.
const lv_image_dsc_t* pageBackdrop() {
  return (page == HOME || page == APPS) && !playModeActive() ? wallBackdrop() : nullptr;
}

static void onGesture(lv_event_t*) {
  // swipes on an app's screen or the controller belong to them; so does a dragged icon
  if (page == APPRUN || playModeActive() || appHolding()) return;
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
  bool toApps = page == HOME && (d == LV_DIR_LEFT || (d == LV_DIR_TOP && startY > 150));
  bool back = d == LV_DIR_RIGHT && page != HOME;
  const App& here = app(page);
  if (here.swipe && (d == LV_DIR_LEFT || d == LV_DIR_RIGHT) && here.swipe(d == LV_DIR_LEFT ? 1 : -1)) {
    lv_indev_wait_release(lv_indev_active());
    fxPage(d == LV_DIR_LEFT ? 1 : -1);
    st.rebuild = true;
    return;
  }
  if (!pull && !toApps && !back) return;
  lv_indev_wait_release(lv_indev_active());  // a swipe is not also a tap
  if (pull) openPage(INBOX);
  else if (toApps) openPage(APPS);
  else goBack();
}

static void populate(lv_obj_t* scr) {
  lv_obj_set_style_bg_color(scr, hex(pal->bg), 0);
  lv_obj_set_scrollable(scr, false);
  if (const lv_image_dsc_t* wall = pageBackdrop()) lv_image_set_src(lv_image_create(scr), wall);
  headerBuild(scr, app(page).title);
  uint32_t began = millis();
  app(page).build(scr);
  if (millis() - began > 80) Serial.printf("ui: page %d took %u ms to build\n", (int)page, (unsigned)(millis() - began));  // a screen that stalls the lights shows up here
  if (page != HOME && !playModeActive()) {  // laid over the content, so the whole corner is "back"
    lv_obj_t* corner = box(scr, 0, 0, 124, page == APPRUN ? 30 : 40, 0, 0);  // apps start at 30
    lv_obj_set_style_bg_opa(corner, LV_OPA_TRANSP, 0);
    headerBackArea(corner);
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
  displayNow();
  uint32_t shown = micros();
  DisplayRows rows = displayRows();
  Serial.printf("update: page %d %s, %.1f ms to build, %.1f ms to draw, %u rows drawn, %u sent\n", (int)page, how,
                (ready - began) / 1000.0f, (shown - ready) / 1000.0f, (unsigned)rows.drawn, (unsigned)rows.sent);
}

// What is around the page is no longer right, so the page cannot just be patched.
static bool frameStale() { return themeStale() || headerStale(); }

void pageRefresh() {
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
  if (fresh && app(page).enter) app(page).enter();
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
    displayNow();
    delay(40);
    M5.Display.invertDisplay(inverted);
  }
  if (sliding) {
    displayAside(slideBuf);
    displaySlide(slideBuf, direction);
  }
}

void pageRoot(Page target) {  // no animation: at start-up, on sleep and for tests
  depth = 0;
  if (target != HOME) stack[depth++] = HOME;
  pendingPage = -1;
  show(target, 1, false);
}

// Pages that show news change in place where they can.
static void updatePage() {
  if (st.rebuild || (st.dirty && app(page).live)) {
    if (tracing) displayNow();  // what was already waiting is not this update's
    uint32_t t = micros();
    displayRows();
    bool patched = !st.rebuild && !frameStale() && app(page).update && app(page).update();
    if (patched) pagerForget(), headerRefresh();
    else pageRefresh();
    st.rebuild = false;
    if (tracing) traceUpdate(patched ? "patched" : "rebuilt", t);
  } else if (st.dirty) {
    headerRefresh();
  }
  st.dirty = false;
}

void pageSettle() {
  if (st.dirty) pageRefresh(), st.dirty = false;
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

bool splashOpen() { return splash; }

// ---------------------------------------------------------------- screensaver and sleep
static uint32_t sleptAt = 0;

static void endSaver() {
  if (!saverRunning()) return;
  saverStop();
  displayForget();
  Serial.println("saver: ended");
  if (!previewing) brightness = 0;  // fades back up; a preview just goes back where it came from
  previewing = false;
  st.rebuild = true;
  lv_obj_invalidate(lv_screen_active());
  lv_obj_invalidate(lv_layer_top());
}

// Rather than going dark, when there is power to spare.
static bool saverWanted() {
  return cfg.saver && saving() < 2 && (cableIn() || cfg.saverAlways) && !playModeActive() && !powerMenuOpen() &&
         !callOpen() && !updateOpen() && !typingOpen() && !recActive() &&
         !apps.settingUp() && !friendsShowing();
}

static void startSaver(int style) {
  quickClose();
  devicesClose();
  chargeClose();
  edgeGlowDrop();
  saverStart(style);
  if (!saverRunning()) return Serial.printf("saver: %d did not start\n", style), void();
  Serial.printf("saver: %d running\n", style);
  // On battery it runs dimmer.
  M5.Display.setBrightness(brightness = min<int>(screenBrightness(), cableIn() ? 90 : 50));
}

// True while a screensaver has the screen. A touch, or anything that wants you, ends it.
static bool pollSaver(bool pressed) {
  if (!saverRunning()) return false;
  bool news = st.ask.active || st.call.ringing || ringing() || blePasskey() || toastWaiting();
  if (pressed || news) {
    endSaver();
    touchSwallow(pressed);  // the touch that ends it does nothing else
    lastActivity = millis();
    return false;
  }
  // Unplugged, the screen goes off unless you asked for this on battery too; very low, always.
  if (previewing && uiIdleMs() > 60000) previewing = false;
  if (!previewing && ((!cableIn() && !cfg.saverAlways) || saving() == 2)) {
    screenSleep();
    return true;
  }
  saverTick(millis());
  return true;
}

void uiWake() {
  lastActivity = millis();
  endSaver();
  if (screenOn) return;
  fxScreen(screenOn = true);
  if (sleptAt && millis() - sleptAt > 5 * 60000 && page != HOME && !playModeActive()) pageRoot(HOME);
  setCpuFrequencyMhz(saving() ? 80 : 240);
  M5.Display.wakeup();
  displayForget();
  brightness = 0;
  st.dirty = true;
  lv_obj_invalidate(lv_screen_active());
}

void screenSleep(bool byButton) {
  if (!screenOn) return;
  locked = byButton;
  endSaver();
  quickClose();
  M5.Display.setBrightness(0);
  M5.Display.sleep();
  fxScreen(screenOn = false);
  edgeGlowDrop();
  devicesClose();
  chargeClose();
  powerMenuClose();
  sleptAt = millis();
  setCpuFrequencyMhz(80);  // enough for Bluetooth and recording
}

bool uiScreenOn() { return screenOn; }
void screenLight() { M5.Display.setBrightness(brightness = screenBrightness()); }

// The screen and touch, ready for drawing. Called first by the start-up animation, which plays
// before anything slow (the card, Bluetooth) is begun, and again by uiBegin().
static void startGraphics() {
  static bool started = false;
  if (started) return;
  started = true;
  lv_init();
  lv_tick_set_cb([] { return (uint32_t)millis(); });
  displayBegin();
  slideBuf = (uint16_t*)ps_malloc(320 * 240 * 2);
  edgeGlowBegin();
  touchBegin();
}

void uiBootSplash() {
  startGraphics();
  screenLight();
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

void uiBegin(const Apps& given) {
  apps = given;
  startGraphics();
  page = playModeActive() ? PLAY : HOME;
  if (app(page).enter) app(page).enter();
  show(page, -1, false);
  uiWake();
  brightness = screenBrightness();  // already lit by the start-up animation: no dip and fade-in
}

void uiShowPage(int target) {
  uiWake();
  endSaver();
  quickClose();  // the test commands go straight to a clean screen
  devicesClose();
  pairingClose();
  chargeClose();
  pageRoot((Page)constrain(target, 0, PAGE_COUNT - 1));
}

// ---------------------------------------------------------------- the circles
void toggleQuiet() {
  cfg.quiet = !cfg.quiet;
  settingsSave();
  toast(cfg.quiet ? "Do Not Disturb on" : "Do Not Disturb off",
        cfg.quiet ? "Urgent alerts only" : "Sound and vibration on", SIGNAL);
  st.rebuild = true;
}

static void toggleVoiceNote() {
  if (recActive()) {
    recStop();
    toast("Voice note saved", "In Recorder", SIGNAL);
  } else if (!recStart()) {
    toast("Could not record", recError(), SIGNAL);
  }
  st.rebuild = true;
}

// The circles while a panel is on top mean what they always mean: left is Back, middle is
// Home, right is the screen's main action (on Devices, "Pair new"). True if a panel had it.
static bool panelKey(int which) {
  if (!devicesOpen() && !pairingOpen() && !chargeOpen() && !quickShowing()) {
    if (friendsShowing()) return friendsKey(which), true;
    if (apps.settingUp()) return apps.setUpKey(which), true;
    return false;
  }
  if (which == 1) {  // Home: put everything away and go there
    quickClose();
    chargeClose();
    if (pairingOpen()) pairingClose();
    devicesClose();
    if (page != HOME) openPage(HOME);
  } else if (quickShowing()) {
    quickClose();
  } else if (chargeOpen()) {
    chargeClose();
  } else if (pairingOpen()) {
    pairingClose();
  } else if (which == 2) {
    showPairing();
  } else {
    devicesClose();
  }
  return true;
}

static bool panelButtons() {
  if (!devicesOpen() && !pairingOpen() && !chargeOpen() && !quickShowing() && !friendsShowing() && !apps.settingUp()) return false;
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
  if (st.ask.active) return;  // handled by askPoll
  uiWake();
  const App& here = app(page);
  if (!held && !playModeActive() && panelKey(which)) return;
  if (playModeActive()) {  // the circles are the game's buttons; see apps/play.cpp
    if (!held && here.action && which == 2) here.action();
  } else if (held) {
    if (which == 0) showDevices();
    else if (which == 1) toggleVoiceNote();
    else screenSleep();
  } else if (which == 1) {
    openPage(page == HOME ? APPS : HOME);
  } else if (which == 0) {
    if (page == HOME) openPage(INBOX);
    else goBack();
  } else if (here.action) {
    here.action();
  }
}

// ---------------------------------------------------------------- loop
// ---- paging under the finger (ui/pager.h) ----
static bool pagerTouch(int* x) {
  M5.update();
  lv_indev_data_t at = {};
  touchRead(&at);
  if (at.state != LV_INDEV_STATE_PRESSED) return false;
  *x = at.point.x;
  return true;
}
static bool pagerTurn(int direction) {
  if (!app(page).swipe(direction)) return false;
  pageRefresh();
  return true;
}
static const PagerHooks PAGER = {pagerTouch, pagerTurn, displayAside};
static bool pagerAllowed() {
  return app(page).paged && app(page).paged() && slideBuf && screenOn && !saving() && !paperTheme() &&
         !lv_obj_get_child_count(lv_layer_top());
}

// Takes a touch over once it is clearly a sideways drag on a screen made of pages.
static void pollPager() {
  static bool down = false, watching = false;
  static lv_point_t from;
  lv_indev_data_t at = {};
  touchRead(&at);
  bool pressed = at.state == LV_INDEV_STATE_PRESSED;
  int end = app(page).pageEnd ? app(page).pageEnd : 224;
  if (pressed && !down) {
    from = at.point;
    watching = pagerAllowed() && from.y >= 30 && from.y < end;
  }
  down = pressed;
  if (appHolding()) watching = false;  // a dragged icon is not a page turn
  if (!pressed || !watching) return;
  int dx = at.point.x - from.x, dy = at.point.y - from.y;
  if (abs(dy) > 24) watching = false;  // that is a swipe up or down
  if (!watching || abs(dx) < 14 || abs(dx) < 2 * abs(dy)) return;
  watching = false;
  int top = app(page).pageTop ? app(page).pageTop : 30;
  int result = pagerRun(PAGER, from.x, dx < 0 ? 1 : -1, top, end - top);
  displayForget();
  if (!result) return;  // no page that way: it stays an ordinary swipe
  touchDrop();  // the drag is not also a tap
  if (result > 0) fxPage(dx < 0 ? 1 : -1);
  lastActivity = millis();
  st.rebuild = true;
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
  if (edgeGlowPoll(millis(), allowed, cableIn())) displayForget();
}

// A press while the screen is dark. Asleep by itself: one touch wakes it. Put to sleep with the side button, so that a
// pocket cannot wake it: two touches in quick succession do.
static void wakeByTouch(uint32_t now) {
  static uint32_t lastTouch = 0;
  bool twice = lastTouch && now - lastTouch < DOUBLE_TAP_MS;
  lastTouch = now;
  if (locked && !twice) return;
  lastTouch = 0;
  uiWake();
  touchSwallow(true);
}

// What the side lights show while nothing happens.
static void chooseLights(uint32_t now) {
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
  fxAmbient(needsYou                                 ? Ambient::Waiting
            : recActive()                            ? Ambient::Recording
            : apps.focusing()                         ? Ambient::Focus
            : !cableIn() && batteryPercent() <= 15   ? Ambient::LowBattery
            : music                                  ? Ambient::Music
            : anyRunning && screenOn                 ? Ambient::Working
            : st.unread && !screenOn && !cfg.quiet   ? Ambient::Unread
                                                     : Ambient::None);
}

// The three circles, for whatever is on top.
static void pollCircles() {
  bool swallowed = touchSwallowed();
  if (powerMenuOpen()) {
    if (!swallowed) powerMenuKeys();
  } else if (callOpen() || ringOpen()) {
    // callPoll and ringPoll have read them
  } else if (typingOpen() && !swallowed) {
    typingKeys();
  } else if (!st.ask.active && !swallowed && !panelButtons() && !playModeActive()) {
    m5::Button_Class* circles[] = {&M5.BtnA, &M5.BtnB, &M5.BtnC};
    for (int i = 0; i < 3; i++) {
      bool clicked = circles[i]->wasClicked();
      if (!clicked && !circles[i]->wasHold()) continue;
      fxTap();
      uiButton(i, !clicked);
    }
  }
}

// Phones and computers that come and go change every page's header, and the list of devices.
static void pollLinks() {
  static uint32_t last = 0;
  uint32_t devices = 1 + bleAway() * 7;  // a fingerprint of who is connected
  for (auto& d : st.devices)
    if (d.used) devices = devices * 31 + d.conn * 8 + d.media * 4 + d.bridge * 2 + d.phone + d.name.length() * 64;
  bool changed = devices != last;
  last = devices;
  st.rebuild |= changed;
  devicesPoll(changed);
}

static void pollBrightness() {
  // dim for the last few seconds, so going dark is never a surprise
  int light = screenBrightness();
  if (!powerMenuOpen() && screenTimeoutMs() >= 10000 && uiIdleMs() > screenTimeoutMs() - 4000) light = max(1, light / 3);
  if (brightness > light) M5.Display.setBrightness(brightness = light);
  if (brightness < light) {  // fade in on wake
    brightness = min<int>(light, brightness + 20);
    M5.Display.setBrightness(brightness);
  }
}

static void draw(uint32_t now) {
  static uint32_t second = 0, busy = 0;
  uint32_t handled = micros();
  lv_timer_handler();
  busy += micros() - handled;
  if (now - second < 1000) return;
  DisplayRows rows = displaySecond();
  if (tracing && rows.drawn)
    Serial.printf("second: page %d, %u rows drawn, %u sent, %u ms busy\n", (int)page, (unsigned)rows.drawn,
                  (unsigned)rows.sent, (unsigned)(busy / 1000));
  second = now, busy = 0;
}

static bool keyPressed() {
  return M5.BtnA.wasPressed() || M5.BtnB.wasPressed() || M5.BtnC.wasPressed() || M5.Touch.getDetail().wasPressed();
}
static bool circleReleased() { return M5.BtnA.wasReleased() || M5.BtnB.wasReleased() || M5.BtnC.wasReleased(); }

static void openSentApp() {
  if (!st.openApp.length() || splash) return;
  uiWake();
  apps.runCard(st.openApp);
  st.openApp = "";
}

// What can lie over a page.
static void pollCovers(uint32_t now) {
  apps.cardPoll(screenOn && !callOpen() && !askOpen() && !updateOpen());
  passkeyPoll();
  callPoll();
  ringPoll();
  askPoll();
  updatePoll();
  toastPoll();
  if (st.ask.active || passkeyOpen()) lastActivity = now;  // stay lit while a decision is pending
}

static void pollPage(uint32_t now, bool touching) {
  // Redrawing while a finger is down, or before the release has been handled, would delete the
  // thing being tapped: with an agent sending news every second, taps would go missing.
  bool busy = touching || touchHeld() || bubblesMoving();
  if (pendingPage >= 0) {
    show((Page)pendingPage, pendingDir);
    pendingPage = -1;
    st.rebuild = false;
    busy = true;
  }
  static uint32_t lastSecond = 0, lastMinute = 0;
  if (now - lastMinute > 30000) {  // countdowns, "5m ago", auto theme
    lastMinute = now;
    st.dirty = true;
  }
  // The controller screen is pressed and held, so it must hear its app while fingers are down.
  if ((!busy || playModeActive()) && !splash && app(page).tick) app(page).tick(now);
  if (now - lastSecond > 500) {
    lastSecond = now;
    headerRefresh();
  }
  if (!busy) updatePage();
}

static void drawScreen(uint32_t now, bool touching) {
  pollBrightness();
  pollPager();
  draw(now);
  // The apps as bubbles go straight to the panel, unless something lies over them or changes what is sent.
  bool plain = !paperTheme() && !edgeGlowing() && !lv_obj_get_child_count(lv_layer_top());
  bubblesPoll(plain ? displayBand(0) : nullptr, displayBand(1));
  pollEdge();
  if (!pagerPrepared() && !touching && pagerAllowed() && uiIdleMs() > 300) {
    lv_refr_now(nullptr);  // anything pending reaches the panel before drawing moves aside
    pagerPrepare(PAGER);
  }
}

static void restWhenIdle() {
  if (previewStyle && !touchHeld()) {
    lv_refr_now(nullptr);  // the key, let go, is on the panel before the screensaver takes it
    startSaver(previewStyle);
    previewing = saverRunning();
    previewStyle = 0;
    return;
  }
  if (st.ask.active || passkeyOpen() || uiIdleMs() <= screenTimeoutMs()) return;
  if (saverWanted()) startSaver(cfg.saver);
  else screenSleep();
}

void uiPoll() {
  uint32_t now = millis();
  // A tap sent over USB counts as a finger: nothing is redrawn under it either way.
  bool touching = touchDown();
  bool tapped = touchOnSaver();
  bool pressed = keyPressed() || tapped;
  powerButtonPoll();
  if (pressed && !screenOn) wakeByTouch(now);
  if (touching && !touchSwallowed()) lastActivity = now, owlTouched();
  if (screenOn) owlPoll();
  chooseLights(now);
  powerViewPoll();
  openSentApp();  // ahead of the screensaver, which a run from the browser has to end
  if (pollSaver(pressed)) return;
  pollSplash();
  pollCovers(now);

  if (!screenOn) return;
  quickPoll();
  if (st.ask.active && quickShowing()) quickClose();  // a question for you comes first
  pollCircles();
  if (!screenOn) return;
  // Cleared after the buttons are read, so the waking tap's release is ignored too.
  if (!touching && !circleReleased()) touchSwallow(false);
  pollLinks();
  if (pairingOpen() || typingOpen() || chargeOpen()) lastActivity = now;

  pollPage(now, touching);
  drawScreen(now, touching);
  restWhenIdle();
}

void uiTrace(bool on, bool all) {
  tracing = on;
  displaySendAll(on && all);
}

void uiShowSaver(int style) {
  uiWake();
  previewStyle = style;
}

void uiShowSplash() {
  uiWake();
  if (!splash) openSplash();
}


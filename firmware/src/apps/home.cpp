// SPDX-License-Identifier: Apache-2.0
// Home (a glance, plus three apps you choose) and the app gallery.
#include <M5Unified.h>
#include <time.h>

#include "services/alarms.h"
#include "ui/app_icons.h"
#include "apps/apps.h"
#include "core/lists.h"
#include "core/media.h"
#include "net/ble.h"
#include "hal/fx.h"
#include "script/script.h"
#include "services/owl.h"
#include "ui/owl_face.h"
#include "apps/pet.h"
#include "core/settings.h"
#include "core/state.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/wallpaper.h"
#include "ui/fonts.h"

struct Launcher {
  Page page;
  const char* name;
  Icon icon;
  bool hot;  // red tile
};
static const Launcher LAUNCHERS[] = {
    {INBOX, "Inbox", Icon::Inbox, false},       {AGENTS, "Agents", Icon::Agents, false},
    {REMOTE, "Music", Icon::Remote, false},    {RECORDER, "Recorder", Icon::Mic, true},
    {FILES, "Files", Icon::Folder, false},      {PLAY, "Play", Icon::Play, false},
    {PET, "Owly", Icon::Owl, false},            {SETTINGS, "Settings", Icon::Settings, false},
    {APPS, "Apps", Icon::Apps, false},          {CALC, "Calc", Icon::Calc, false},
    {FOCUS, "Focus", Icon::Timer, false},       {SCRIPTS, "Scripts", Icon::Code, false},
    {WIFI, "Wi-Fi", Icon::Wifi, false},         {CLOCKAPP, "Clock", Icon::Clock, false},
    {TODO, "To-do", Icon::Check, false},        {NOTES, "Notes", Icon::Pencil, false},
    {SPEND, "Expenses", Icon::Wallet, false},
};  // the saved Home dock refers to these by position: only add at the end
static const int CHOICES = 17, ALL_APPS = 8;

const char* launcherName(int choice) { return LAUNCHERS[choice < CHOICES ? choice : ALL_APPS].name; }
int launcherCount() { return CHOICES; }

static int waitingCount() {
  int n = 0;
  for (auto& s : st.sessions) n += s.used && s.state == "waiting";
  return n;
}
static int badgeFor(Page page) { return page == INBOX ? st.unread : page == AGENTS ? waitingCount() : 0; }

// On a wallpaper a cell has no box of its own, only a veil while it is pressed.
static void see_through(lv_obj_t* cell) {
  if (!wallBackdrop()) return;
  lv_obj_set_style_bg_opa(cell, LV_OPA_TRANSP, 0);
  lv_obj_set_style_bg_opa(cell, LV_OPA_70, LV_STATE_PRESSED);
}

static void badge(lv_obj_t* parent, int x, int y, int count) {
  if (count <= 0) return;
  lv_obj_t* b = box(parent, x, y, 20, 20, SIGNAL, LV_RADIUS_CIRCLE);
  lv_obj_center(label(b, String(min(count, 99)), &owlyFont12, PAPER, 0, 0));
}

static uint32_t tileColour(const Launcher&) { return darkTheme() ? APP_DISC : INK; }

static void onOpen(lv_event_t* e) { openPage((Page)(intptr_t)lv_event_get_user_data(e)); }

// ---------------------------------------------------------------- choosing a dock app
static int picking = -1;  // which of the three spots, or -1

static void onPick(lv_event_t* e) {
  cfg.dock[picking] = (uint8_t)(intptr_t)lv_event_get_user_data(e);
  settingsSave();
  picking = -1;
  rebuildPage();
}

static void onHoldDock(lv_event_t* e) {
  picking = (int)(intptr_t)lv_event_get_user_data(e);
  rebuildPage();
}

static void picker(lv_obj_t* scr) {  // every choice at once: four rows of five
  static_assert(CHOICES <= 20, "a fifth row would not fit on the screen");
  for (int i = 0; i < CHOICES; i++) {
    const Launcher& a = LAUNCHERS[i];
    lv_obj_t* cell = box(scr, 5 + (i % 5) * 62, 29 + (i / 5) * 52, 62, 49, pal->bg, 12);
    see_through(cell);
    iconTile(cell, 15, 1, 32, tileColour(a), a.icon);
    lv_obj_align(label(cell, a.name, &owlyFont12, pal->text, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -1);
    pressable(cell, onPick, i);
  }
}

// ---------------------------------------------------------------- home
static lv_obj_t* tile;
static enum { TILE_CLOCK, TILE_MAIL, TILE_RUN, TILE_WAVE } tileMode;
static String headline;

static void drawTile(lv_event_t* e) {
  lv_layer_t* layer = lv_event_get_layer(e);
  lv_area_t a;
  lv_obj_get_coords(lv_event_get_target_obj(e), &a);
  float cx = (a.x1 + a.x2 + 1) / 2.0f, cy = (a.y1 + a.y2 + 1) / 2.0f;

  if (tileMode == TILE_MAIL) {
    float y = cy + sinf(millis() / 300.0f) * 3;
    shape(layer, cx, y, 54, 38, PAPER, 7);
    stroke(layer, cx - 23, y - 15, cx, y + 3, 3, 0x17171B);
    stroke(layer, cx + 23, y - 15, cx, y + 3, 3, 0x17171B);
    shape(layer, cx + 27, y - 19, 16, 16, SIGNAL);
  } else if (tileMode != TILE_CLOCK) {
    OwlPose pose = idlePose();
    Mood mood = owlMood();  // being picked up or shaken shows, whatever else is going on
    if (mood == OWL_DIZZY || mood == OWL_ANGRY || mood == OWL_PLAYFUL || mood == OWL_GRUMPY || mood == OWL_HOT)
      pose = owlPose();
    pose.carve = 0x0C0C0E;
    uint32_t now = millis();
    if (tileMode == TILE_RUN) pose.orbit = now | 1;
    if (tileMode == TILE_WAVE) {
      pose.alert = true;
      pose.bob = 3 - fabsf(sinf(now / 240.0f)) * 6;
      pose.flap = fabsf(sinf(now / 120.0f)) * 6;
    }
    drawOwl(layer, cx, cy, 1.0f, pose);
  } else if (!cfg.homeClock) {  // the owl itself, feeling whatever it feels
    OwlPose pose = owlPose();
    pose.carve = 0x0C0C0E;
    drawOwl(layer, cx, cy, 1.0f, pose);
    if (owlMood() == OWL_ASLEEP)
      for (int i = 0; i < 3; i++) {
        float t = fmodf(millis() / 2400.0f + i / 3.0f, 1.0f);
        dotText(layer, "Z", cx + 16 + t * 14, cy - 10 - t * 24, 1.0f + t, 0x9C9CA6);
      }
  } else {  // a clean dial with a red hour hand
    int r = (a.x2 - a.x1 + 1) / 2 - 8;
    for (int i = 0; i < 12; i++) {
      float an = i * PI / 6;
      shape(layer, cx + sinf(an) * r, cy - cosf(an) * r, i % 3 ? 3 : 5, i % 3 ? 3 : 5, i % 3 ? 0x55555E : SIGNAL);
    }
    if (!st.clockSet) return;
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    auto hand = [&](float turns, int length, int width, uint32_t colour) {
      float an = turns * 2 * PI;
      stroke(layer, cx, cy, cx + sinf(an) * length, cy - cosf(an) * length, width, colour);
    };
    hand((t.tm_hour % 12 + t.tm_min / 60.0f) / 12, r - 17, 5, SIGNAL);
    hand((t.tm_min + t.tm_sec / 60.0f) / 60, r - 7, 3, PAPER);
    hand(t.tm_sec / 60.0f, r - 4, 1, SIGNAL);
    shape(layer, cx, cy, 7, 7, PAPER);
  }
}

static void dockCell(lv_obj_t* scr, int spot, int y, int size) {
  int choice = cfg.dock[spot] < CHOICES ? cfg.dock[spot] : ALL_APPS;
  const Launcher& a = LAUNCHERS[choice];
  lv_obj_t* cell = box(scr, 16 + spot * 99, y - 3, 90, BOTTOM - (y - 3), pal->bg, 16);
  lv_obj_set_style_bg_color(cell, hex(pal->card), LV_STATE_PRESSED);
  see_through(cell);
  iconTile(cell, (90 - size) / 2, 2, size, tileColour(a), a.icon);
  lv_obj_align(label(cell, a.name, &owlyFont12, pal->text, 0, 0), LV_ALIGN_BOTTOM_MID, 0, 0);
  badge(cell, 45 + size / 2 - 16, 0, badgeFor(a.page));
  pressable(cell, onOpen, a.page);
  holdable(cell, onHoldDock, spot);
}

static void buildHome(lv_obj_t* scr) {
  if (picking >= 0) {
    tile = nullptr;  // the page it belonged to is gone
    picker(scr);
    return;
  }
  int running = 0, waiting = 0;
  const Session* lead = nullptr;  // the one the headline talks about
  for (auto& s : st.sessions) {
    if (!s.used) continue;
    running += s.state == "running";
    waiting += s.state == "waiting";
    if (s.state == "waiting" || (s.state == "running" && !waiting)) lead = &s;
  }
  String who = lead ? lead->agent + (lead->host.length() ? " on " + lead->host : "") : "";

  String top, sub;
  if (waiting) {
    top = waiting == 1 ? "1 agent" : String(waiting) + " agents";
    headline = "Waiting";
    sub = who;
    tileMode = TILE_WAVE;
  } else if (running) {
    top = running == 1 ? "1 agent" : String(running) + " agents";
    headline = "Working";
    sub = lead && lead->doing.length() ? lead->doing : who;
    tileMode = TILE_RUN;
  } else if (st.unread) {
    top = "Unread";
    headline = String(st.unread) + " new";
    sub = st.noteCount ? st.notes[0].app + ": " + st.notes[0].title : "";
    tileMode = TILE_MAIL;
  } else {
    top = "";
    headline = "Clear";
    sub = "Time not set";
    if (st.clockSet) {
      time_t now = time(nullptr);
      struct tm t;
      localtime_r(&now, &t);
      char date[24];
      String alarm = alarmNext();
      strftime(date, sizeof(date), alarm.length() ? "%a %d %b" : "%A, %d %B", &t);  // room for both
      sub = date;
      if (alarm.length()) sub += "  -  alarm " + alarm;
      if (todoOpen()) sub += "  -  " + String(todoOpen()) + " to do";
    }
    tileMode = TILE_CLOCK;
  }

  // What the row under the hero says, if anything: what is playing, else the latest message.
  bool linked = st.phone || st.computers;
  bool call = st.call.ringing || st.call.active;
  bool playing = mediaKnown() && !call, message = linked && st.noteCount && !call,
       hasRow = call || playing || message || !linked;

  // The hero card stays white in both themes, so it reads as the one thing to look at.
  int tall = hasRow ? 98 : 124;  // with nothing to add, the hero takes the room
  lv_obj_t* hero = box(scr, 8, 30, 304, tall, HERO, 24);
  label(hero, top, &owlyFont14, HERO_INK, 18, hasRow ? 9 : 14);
  int face = hasRow ? 82 : 92, room = 304 - face - 10 - 18 - 14;  // left of the tile, with air
  float pitch = min(hasRow ? 6.0f : 6.6f, (float)room / (headline.length() * 6 - 1));
  int middle = tall / 2 - lroundf(pitch * 3.5f) + (top.length() ? 0 : -8);
  dotLabel(hero, headline, 18, middle, pitch, SIGNAL);
  marquee(label(hero, sub, &owlyFont12, GREY, 18, tall - 23, room + 6));
  tile = box(hero, 304 - face - 10, (tall - face) / 2, face, face, 0x0C0C0E, 20);
  lv_obj_add_event_cb(tile, drawTile, LV_EVENT_DRAW_MAIN_END, nullptr);
  pressable(hero, onOpen, waiting || running ? AGENTS : INBOX);

  if (hasRow) {
    lv_obj_t* row = box(scr, 8, 132, 304, 42, pal->card, 18);
    if (wallBackdrop()) lv_obj_set_style_bg_opa(row, 225, 0);
    String title, line;
    int inset = 14;
    if (call) {
      title = (st.call.ringing ? "Incoming call  " : "On a call  ") + st.call.who;
      line = "Tap for call controls";
    } else if (playing) {
      title = np.title;
      line = np.artist.length() ? np.artist : np.app;
      if (mediaSource().length()) line += "  -  " + mediaSource();
      equalizer(row, 14, 11, 20, 20, SIGNAL, mediaPlaying());
      inset = 48;
    } else if (message) {
      title = st.notes[0].app + "  " + st.notes[0].title;
      line = cfg.hide ? String("Tap to read") : st.notes[0].body;
    } else {
      title = "Not connected";
      line = String("Pair with ") + bleName();
    }
    marquee(label(row, title, &owlyFont14, pal->text, inset, 4, 268 - inset));
    marquee(label(row, line, &owlyFont12, pal->dim, inset, 23, 268 - inset));
    label(row, LV_SYMBOL_RIGHT, &owlyFont14, pal->accent, 280, 13);
    if (call) pressable(row, [](lv_event_t*) { uiShowCall(); });
    else if (playing) pressable(row, onOpen, REMOTE);
    else if (message) pressable(row, onOpen, INBOX);
    else pressable(row, [](lv_event_t*) { showDevices(); });
  }

  for (int i = 0; i < 3; i++) dockCell(scr, i, hasRow ? 178 : 162, hasRow ? 39 : 52);
}

static void tickHome(uint32_t now) {
  static uint32_t last = 0;
  if (picking >= 0 || !tile) return;
  uint32_t every = tileMode == TILE_CLOCK && cfg.homeClock ? 1000 : saving() ? 200 : 33;
  if (now - last < every) return;
  last = now;
  lv_obj_invalidate(tile);
}

static bool backHome() {
  if (picking < 0) return false;
  picking = -1;
  return true;
}
static void enterHome() { picking = -1; }

const App homeApp = {"Home", buildHome, tickHome, toggleQuiet, backHome, enterHome, true};

// ---------------------------------------------------------------- gallery
// Pages of large round icons, the everyday ones first; -1 is an empty place. Apps from the card follow.
static const int BUILT_IN = 3;
static const int8_t PAGES[BUILT_IN][6] = {{0, 1, 2, 13, 14, 7}, {15, 16, 9, 3, 4, 6}, {10, 5, 11, 12, -1, -1}};
static int shelf = 0;
static String cardApps[APP_ICON_SLOTS];
static int cardCount = 0;
static int shelves() { return BUILT_IN + (cardCount + 5) / 6; }

static void onCardApp(lv_event_t* e) { runnerOpen(cardApps[(intptr_t)lv_event_get_user_data(e)]); }

static bool turn(int direction) {
  int next = shelf + direction;
  if (next < 0 || next >= shelves()) return false;  // past the first page, a swipe goes back
  shelf = next;
  return true;
}
static void onDots(lv_event_t*) {
  shelf = (shelf + 1) % shelves();
  rebuildPage();
}

static void buildApps(lv_obj_t* scr) {
  if (shelf >= shelves()) shelf = 0;
  for (int i = 0; i < 6 && shelf >= BUILT_IN; i++) {  // apps from the card
    int n = (shelf - BUILT_IN) * 6 + i;
    if (n >= cardCount) break;
    lv_obj_t* cell = box(scr, 4 + (i % 3) * 104, 31 + (i / 3) * 98, 104, 94, pal->bg, 18);
    lv_obj_set_style_bg_color(cell, hex(pal->card), LV_STATE_PRESSED);
    see_through(cell);
    appIconTile(cell, 19, 4, n, cardApps[n]);
    lv_obj_t* name = label(cell, appTitle(cardApps[n]), &owlyFont14, pal->text, 0, 0, 100);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -3);
    pressable(cell, onCardApp, n);
  }
  for (int i = 0; i < 6 && shelf < BUILT_IN; i++) {
    if (PAGES[shelf][i] < 0) continue;
    const Launcher& a = LAUNCHERS[PAGES[shelf][i]];
    lv_obj_t* cell = box(scr, 4 + (i % 3) * 104, 31 + (i / 3) * 98, 104, 94, pal->bg, 18);
    lv_obj_set_style_bg_color(cell, hex(pal->card), LV_STATE_PRESSED);
    see_through(cell);
    iconTile(cell, 19, 4, 66, tileColour(a), a.icon);
    lv_obj_align(label(cell, a.name, &owlyFont14, pal->text, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -3);
    badge(cell, 72, 2, badgeFor(a.page));
    pressable(cell, onOpen, a.page);
  }
  lv_obj_t* dots = box(scr, 80, 226, 160, 14, pal->bg, 0);
  if (wallBackdrop()) lv_obj_set_style_bg_opa(dots, LV_OPA_TRANSP, 0);
  for (int i = 0, x = 80 - (shelves() * 12 + 2) / 2; i < shelves(); i++) {
    box(dots, x, 4, i == shelf ? 14 : 6, 6, i == shelf ? SIGNAL : pal->raised, 3);
    x += i == shelf ? 20 : 12;
  }
  lv_obj_set_ext_click_area(dots, 6);
  pressable(dots, onDots);
}

static void enterApps() {
  shelf = 0;
  cardCount = scriptApps(cardApps, APP_ICON_SLOTS);
  appIconsForget();
}

const App appsApp = {"Apps", buildApps, nullptr, nullptr, nullptr, enterApps, true, turn, true};

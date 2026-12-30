// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Home (a glance, plus three apps you choose) and the app gallery.
#include <Arduino.h>
#include <Preferences.h>
#include <time.h>

#include "services/alarms.h"
#include "ui/app_art.h"
#include "ui/app_icons.h"
#include "ui/views/bubble_view.h"
#include "apps/apps.h"
#include "core/data/folders.h"
#include "core/built_from.h"
#include "core/data/lists.h"
#include "core/store.h"
#include "core/music/media.h"
#include "net/ble.h"
#include "hal/fx.h"
#include "script/script.h"
#include "services/owl.h"
#include "ui/owl_face.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/state.h"
#include "ui/ui.h"
#include "ui/ui_kit.h"
#include "ui/wallpaper.h"
#include "ui/fonts.h"
#include "core/lang.h"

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
    {WEATHER, "Weather", Icon::Partly, false},
    {CARDS, "Cards", Icon::Qr, false},
    {TORCHLIGHT, "Torch", Icon::Torch, false},
    {COMPUTER, "Computer", Icon::Computer, false},
};  // the saved Home dock refers to these by position: only add at the end
static const int CHOICES = sizeof(LAUNCHERS) / sizeof(*LAUNCHERS), ALL_APPS = 8;

const char* launcherName(int choice) { return LAUNCHERS[choice < CHOICES ? choice : ALL_APPS].name; }
int launcherCount() { return CHOICES; }

static int waitingCount() {
  int n = 0;
  for (auto& s : st.sessions) n += s.used && s.state == "waiting";
  return n;
}
static int badgeFor(Page page) { return page == INBOX ? st.unread : page == AGENTS ? waitingCount() : 0; }

// On a wallpaper a cell has no box of its own, only a veil while it is pressed.
static void see_through(lv_obj_t* cell);

// A name over a picture stands on a plate of its own, as wide as the word, or the picture's edges run through it.
static void plate(lv_obj_t* name) {
  if (!wallBackdrop()) return;
  lv_point_t size;
  lv_text_get_size(&size, lv_label_get_text(name), lv_obj_get_style_text_font(name, LV_PART_MAIN), 0, 0, LV_COORD_MAX,
                   LV_TEXT_FLAG_NONE);
  lv_obj_set_width(name, min<int32_t>(size.x + 12, 100));
  lv_obj_set_style_pad_hor(name, 6, 0);
  lv_obj_set_style_radius(name, 8, 0);
  lv_obj_set_style_bg_color(name, hex(pal->bg), 0);
  lv_obj_set_style_bg_opa(name, 225, 0);
}

// The name under an app or a folder.
static void caption(lv_obj_t* cell, const String& text, const lv_font_t* font, int y, int width = 0) {
  lv_obj_t* name = label(cell, text, font, pal->text, 0, 0, width);
  lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
  plate(name);
  lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, y);
}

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

static void picker(lv_obj_t* scr) {  // rows of five; half of the fifth shows, so that you see there are more
  lv_obj_t* list = box(scr, 0, 29, 320, 240 - 29, pal->bg, 0);
  lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
  lv_obj_set_scrollable(list, true);
  lv_obj_set_scroll_dir(list, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(list, LV_SCROLLBAR_MODE_OFF);
  for (int i = 0; i < CHOICES; i++) {
    const Launcher& a = LAUNCHERS[i];
    lv_obj_t* cell = box(list, 5 + (i % 5) * 62, (i / 5) * 47, 62, 47, pal->bg, 12);
    see_through(cell);
    appTile(cell, 15, 1, 32, a.icon);
    lv_obj_align(label(cell, a.name, &owlyFont12, pal->text, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -1);
    pressable(cell, onPick, i);
  }
}

// ---------------------------------------------------------------- home
static lv_obj_t* tile;
static enum { TILE_CLOCK, TILE_MAIL, TILE_RUN, TILE_WAVE } tileMode;
static Words subWords, titleWords, lineWords;
static BuiltFrom homeMade;  // what the page was built from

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
  appTile(cell, (90 - size) / 2, 2, size, a.icon);
  caption(cell, a.name, &owlyFont12, 0);
  badge(cell, 45 + size / 2 - 16, 0, badgeFor(a.page));
  pressable(cell, onOpen, a.page);
  holdable(cell, onHoldDock, spot);
}

// What Home has to say: the hero card, and the row under it.
struct Glance {
  decltype(tileMode) face = TILE_CLOCK;
  String top, headline, sub;
  enum Row { NOTHING, CALL, PLAYING, MESSAGE, UNLINKED } row = NOTHING;
  String title, line;
};
// With nothing going on: the date, the next alarm and what is left to do.
static void glanceQuiet(Glance& g) {
  g.top = "";
  g.headline = "Clear";
  g.sub = "Time not set";
  if (st.clockSet) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    char date[24];
    String alarm = alarmNext();
    dateText(date, sizeof(date), alarm.length() ? DATE_WEEKDAY_SHORT : DATE_LONG, t.tm_wday, t.tm_mday, t.tm_mon, cfg.lang);  // room for both
    g.sub = date;
    if (alarm.length()) g.sub += "  -  " + T("Alarm") + " " + alarm;
    if (todoOpen()) g.sub += "  -  " + String(todoOpen()) + " " + T("To-do");
  }
}

// What the row under the hero says, if anything: what is playing, else the latest message.
static void glanceRow(Glance& g) {
  bool linked = st.phone || st.computers;
  if (st.call.ringing || st.call.active) {
    g.row = Glance::CALL;
    g.title = (st.call.ringing ? "Incoming call  " : "On a call  ") + st.call.who;
    g.line = "Tap for call controls";
  } else if (mediaKnown()) {
    g.row = Glance::PLAYING;
    g.title = np.title;
    g.line = np.artist.length() ? np.artist : np.app;
    if (mediaSource().length()) g.line += "  -  " + mediaSource();
  } else if (linked && st.noteCount) {
    g.row = Glance::MESSAGE;
    g.title = st.notes[0].app + "  " + st.notes[0].title;
    g.line = cfg.hide ? String("Tap to read") : st.notes[0].body;
  } else if (!linked) {
    g.row = Glance::UNLINKED;
    g.title = "Not connected";
    g.line = String("Pair with ") + bleName();
  }
}

static Glance glance() {
  Glance g;
  String &top = g.top, &headline = g.headline, &sub = g.sub;
  int running = 0, waiting = 0;
  const Session* lead = nullptr;  // the one the headline talks about
  for (auto& s : st.sessions) {
    if (!s.used) continue;
    running += s.state == "running";
    waiting += s.state == "waiting";
    if (s.state == "waiting" || (s.state == "running" && !waiting)) lead = &s;
  }
  String who = lead ? lead->agent + (lead->host.length() ? " on " + lead->host : "") : "";

  if (waiting) {
    top = waiting == 1 ? "1 agent" : String(waiting) + " agents";
    headline = "Waiting";
    sub = who;
    g.face = TILE_WAVE;
  } else if (running) {
    top = running == 1 ? "1 agent" : String(running) + " agents";
    headline = "Working";
    sub = lead && lead->doing.length() ? lead->doing : who;
    g.face = TILE_RUN;
  } else if (st.unread) {
    top = "Unread";
    headline = String(st.unread) + " new";
    sub = st.noteCount ? st.notes[0].app + ": " + st.notes[0].title : "";
    g.face = TILE_MAIL;
  } else {
    glanceQuiet(g);
  }

  glanceRow(g);
  return g;
}

// Everything that decides which objects Home has. The words that change most are changed in place.
static BuiltFrom homeKey(const Glance& g) {
  BuiltFrom k;
  k.number(picking).number(g.face).text(g.top.c_str()).text(g.headline.c_str()).number(g.row);
  k.number(g.row == Glance::PLAYING && mediaPlaying());
  for (uint8_t choice : cfg.dock) k.number(choice).number(badgeFor(LAUNCHERS[choice < CHOICES ? choice : ALL_APPS].page));
  return k;
}

static bool updateHome() {
  if (picking >= 0) return true;  // the choices do not depend on any news
  Glance g = glance();
  if (!(homeKey(g) == homeMade)) return false;
  if (subWords.say(g.sub)) marquee(subWords.label);
  if (titleWords.say(g.title)) marquee(titleWords.label);
  if (lineWords.say(g.line)) marquee(lineWords.label);
  return true;
}

static void buildHome(lv_obj_t* scr) {
  subWords = titleWords = lineWords = Words();
  if (picking >= 0) {
    tile = nullptr;  // the page it belonged to is gone
    picker(scr);
    return;
  }
  Glance g = glance();
  homeMade = homeKey(g);
  tileMode = g.face;
  bool hasRow = g.row != Glance::NOTHING;

  // The hero card stays white in both themes, so it reads as the one thing to look at.
  int tall = hasRow ? 98 : 124;  // with nothing to add, the hero takes the room
  lv_obj_t* hero = box(scr, 8, 30, 304, tall, HERO, 24);
  label(hero, g.top, &owlyFont14, HERO_INK, 18, hasRow ? 9 : 14);
  int face = hasRow ? 82 : 92, room = 304 - face - 10 - 18 - 14;  // left of the tile, with air
  float pitch = min(hasRow ? 6.0f : 6.6f, (float)room / (g.headline.length() * 6 - 1));
  int middle = tall / 2 - lroundf(pitch * 3.5f) + (g.top.length() ? 0 : -8);
  dotLabel(hero, g.headline, 18, middle, pitch, SIGNAL);
  subWords.on(marquee(label(hero, g.sub, &owlyFont12, GREY, 18, tall - 23, room + 6)), &owlyFont12, g.sub);
  tile = box(hero, 304 - face - 10, (tall - face) / 2, face, face, 0x0C0C0E, 20);
  lv_obj_add_event_cb(tile, drawTile, LV_EVENT_DRAW_MAIN_END, nullptr);
  pressable(hero, onOpen, tileMode == TILE_WAVE || tileMode == TILE_RUN ? AGENTS : INBOX);

  if (hasRow) {
    lv_obj_t* row = box(scr, 8, 132, 304, 42, pal->card, 18);
    if (wallBackdrop()) lv_obj_set_style_bg_opa(row, 225, 0);
    int inset = g.row == Glance::PLAYING ? 48 : 14;
    if (g.row == Glance::PLAYING) equalizer(row, 14, 11, 20, 20, SIGNAL, mediaPlaying());
    titleWords.on(marquee(label(row, g.title, &owlyFont14, pal->text, inset, 4, 268 - inset)), &owlyFont14, g.title);
    lineWords.on(marquee(label(row, g.line, &owlyFont12, pal->dim, inset, 23, 268 - inset)), &owlyFont12, g.line);
    label(row, LV_SYMBOL_RIGHT, &owlyFont14, pal->accent, 280, 13);
    if (g.row == Glance::CALL) pressable(row, [](lv_event_t*) { uiShowCall(); });
    else if (g.row == Glance::PLAYING) pressable(row, onOpen, REMOTE);
    else if (g.row == Glance::MESSAGE) pressable(row, onOpen, INBOX);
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

const App homeApp = {"Home", buildHome, tickHome, toggleQuiet, backHome, enterHome, true, nullptr, nullptr, 0, 0, updateHome};

// ---------------------------------------------------------------- gallery
// One list of places, six to a page: the apps on the shelf, then the folders, then the apps from the
// card. A folder that grows past six pages the same way. Hold an app and drag it onto a folder, or
// onto another app to make a new folder of the two. Inside a folder, drag it to the strip at the
// bottom to take it out. Touch a folder's name to rename it.
enum Kind : uint8_t { APP, CARD, FOLDER };
struct Spot {
  Kind kind;
  int8_t index;  // a number in LAUNCHERS, in cardApps, or a folder number
};
static const int PER_PAGE = 6, MOST = CHOICES + Folders::MAX + APP_ICON_SLOTS;
static int shelf = 0, openGroup = -1, shelfBeforeGroup = 0;
static String cardApps[APP_ICON_SLOTS];
static int cardCount = 0;

static Folders layout;
static bool layoutRead = false;
static void readLayout() {
  if (layoutRead) return;
  layoutRead = true;
  Preferences p;
  p.begin("owly", true);
  bool saved = p.isKey("folders");
  String text = saved ? p.getString("folders", "") : String();
  p.end();
  if (saved) layout.load(text.c_str());
  else foldersShipped(layout);
}
static void saveLayout() {
  Preferences p;
  p.begin("owly", false);
  p.putString("folders", layout.save().c_str());
  p.end();
}
static std::string keyOf(Spot s);
// An app taken off the card leaves its folder. Only with the card in: no card also means no apps.
static void pruneCards() {
  bool changed = false;
  for (const std::string& key : layout.keys()) {
    if (key[0] != 'C') continue;
    bool there = false;
    for (int c = 0; c < cardCount; c++) there |= keyOf({CARD, (int8_t)c}) == key;
    if (!there) layout.forget(key), changed = true;
  }
  if (changed) layout.tidy(), saveLayout();
}
static std::string keyOf(Spot s) {
  return s.kind == APP ? "L" + std::to_string(s.index) : std::string("C") + cardApps[s.index].c_str();
}
static bool same(Spot a, Spot b) { return a.kind == b.kind && a.index == b.index; }

// What is in a folder, or on the shelf (-1): built-in apps, then folders (on the shelf), then card apps.
static int spots(int folder, Spot* out) {
  int n = 0;
  for (int i = 0; i < CHOICES; i++)
    if (i != ALL_APPS && layout.where(keyOf({APP, (int8_t)i})) == folder) out[n++] = {APP, (int8_t)i};
  if (folder < 0)
    for (int f = 0; f < Folders::MAX; f++)
      if (layout.exists(f)) out[n++] = {FOLDER, (int8_t)f};
  for (int c = 0; c < cardCount; c++)
    if (layout.where(keyOf({CARD, (int8_t)c})) == folder) out[n++] = {CARD, (int8_t)c};
  return n;
}
static int shelves() {
  Spot all[MOST];
  return max(1, (spots(openGroup, all) + PER_PAGE - 1) / PER_PAGE);
}

static void onCardApp(lv_event_t* e) { runnerOpen(cardApps[(intptr_t)lv_event_get_user_data(e)]); }
static void onGroup(lv_event_t* e) {
  openGroup = (int)(intptr_t)lv_event_get_user_data(e);
  shelfBeforeGroup = shelf;
  shelf = 0;
  rebuildPage();
}

static bool appsBubbles() { return cfg.appsLook == 1; }
static bool turn(int direction) {
  if (appsBubbles()) return false;
  int next = shelf + direction;
  if (next < 0 || next >= shelves()) return false;  // past the first page, a swipe goes back
  shelf = next;
  return true;
}
static bool backApps() {
  if (openGroup < 0) return false;
  openGroup = -1;
  shelf = shelfBeforeGroup;
  return true;
}
static void onDots(lv_event_t*) {
  shelf = (shelf + 1) % shelves();
  rebuildPage();
}

// ---- naming a folder
static int naming = -1;
static void onNamed(const String& name) {
  if (naming >= 0 && name.length()) {
    layout.rename(naming, name.c_str());
    saveLayout();
  }
  naming = -1;
  rebuildPage();
}
static void nameFolder(int folder) {
  naming = folder;
  typeText("Folder name", layout.name(folder).c_str(), Folders::NAME, onNamed);
}
static void onRename(lv_event_t*) {
  if (openGroup >= 0) nameFolder(openGroup);
}

// ---- moving an app: hold it, drag it, let go
struct Target {
  lv_obj_t* obj;
  Spot spot;
};
static Target targets[PER_PAGE];
static int targetCount = 0, hovered = -1;
static bool lifting = false;
static Spot lifted;
static lv_obj_t *ghost = nullptr, *strip = nullptr;
static bool holding() { return lifting; }

static void endLift() {
  lifting = false;
  hovered = -1;
  if (ghost) lv_obj_delete(ghost);
  if (strip) lv_obj_delete(strip);
  ghost = strip = nullptr;
}
static bool over(lv_obj_t* o, const lv_point_t& p) {
  lv_area_t a;
  lv_obj_get_coords(o, &a);
  return p.x >= a.x1 && p.x <= a.x2 && p.y >= a.y1 && p.y <= a.y2;
}
static int targetAt(const lv_point_t& p) {
  for (int i = 0; i < targetCount; i++)
    if (!same(targets[i].spot, lifted) && over(targets[i].obj, p)) return i;
  return -1;
}
static void glow(int i, bool on) {  // the place it would go to
  if (i < 0) return;
  lv_obj_t* o = targets[i].obj;
  if (targets[i].spot.kind == FOLDER) {
    lv_obj_set_style_bg_color(o, hex(on ? SIGNAL : pal->raised), 0);
  } else {
    lv_obj_set_style_bg_color(o, hex(on ? SIGNAL : pal->bg), 0);
    lv_obj_set_style_bg_opa(o, on ? LV_OPA_40 : wallBackdrop() ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  }
}
static void onMove(lv_event_t*);
static void onLift(lv_event_t* e) {
  endLift();
  intptr_t v = (intptr_t)lv_event_get_user_data(e);
  lifted = {(Kind)(v / 100), (int8_t)(v % 100)};
  lifting = true;
  if (lifted.kind == APP) {
    ghost = appTile(lv_layer_top(), 0, 0, 56, LAUNCHERS[lifted.index].icon);
  } else {
    ghost = box(lv_layer_top(), 0, 0, 56, 56, pal->raised, 14);
    appIconTile(ghost, -5, -5, lifted.index, cardApps[lifted.index], 66);
  }
  lv_obj_set_clickable(ghost, false);
  if (openGroup >= 0) {
    strip = box(lv_layer_top(), 8, 190, 304, 36, pal->raised, 14);
    lv_obj_set_clickable(strip, false);
    lv_obj_center(label(strip, "Take out", &owlyFont14, pal->text, 0, 0));
  }
  onMove(nullptr);
}
static void onMove(lv_event_t*) {
  if (!lifting || !lv_indev_active()) return;
  lv_point_t p;
  lv_indev_get_point(lv_indev_active(), &p);
  lv_obj_set_pos(ghost, constrain(p.x - 28, 0, 320 - 56), constrain(p.y - 28, 0, 240 - 56));
  int now = openGroup < 0 ? targetAt(p) : -1;
  if (now != hovered) glow(hovered, false), glow(now, true), hovered = now;
  if (strip) lv_obj_set_style_bg_color(strip, hex(p.y >= 180 ? SIGNAL : pal->raised), 0);
}
static void onDrop(lv_event_t*) {
  if (!lifting) return;
  lv_point_t p = {-1, -1};
  if (lv_indev_active()) lv_indev_get_point(lv_indev_active(), &p);
  Spot moving = lifted;
  int onto = openGroup < 0 ? targetAt(p) : -1;
  bool out = openGroup >= 0 && p.y >= 180;
  Spot to = onto >= 0 ? targets[onto].spot : Spot{APP, -1};
  endLift();
  int made = -1;
  if (out) {
    layout.put(keyOf(moving), -1);
  } else if (onto >= 0 && to.kind == FOLDER) {
    layout.put(keyOf(moving), to.index);
  } else if (onto >= 0) {  // dropped on another app: the two make a folder
    made = layout.make("Folder");
    if (made >= 0) layout.put(keyOf(to), made), layout.put(keyOf(moving), made);
  } else {
    return rebuildPage();  // let go over nothing: it stays where it was
  }
  saveLayout();
  fxPage(1);
  if (openGroup >= 0 && !layout.exists(openGroup)) backApps();  // the last one left
  if (made >= 0) {  // open the new folder and ask what to call it
    shelfBeforeGroup = shelf;
    openGroup = made;
    shelf = 0;
    rebuildPage();
    nameFolder(made);
    return;
  }
  rebuildPage();
}
static void draggable(lv_obj_t* cell, Spot s) {
  holdable(cell, onLift, s.kind * 100 + s.index);
  lv_obj_add_event_cb(cell, onMove, LV_EVENT_PRESSING, nullptr);
  lv_obj_add_event_cb(cell, onDrop, LV_EVENT_RELEASED, nullptr);
  lv_obj_add_event_cb(cell, onDrop, LV_EVENT_PRESS_LOST, nullptr);
  if (targetCount < PER_PAGE) targets[targetCount++] = {cell, s};
}

static lv_obj_t* appCell(lv_obj_t* scr, int place, int top, int height) {
  lv_obj_t* cell = box(scr, 4 + (place % 3) * 104, top + (place / 3) * height, 104, height - 4, pal->bg, 18);
  lv_obj_set_style_bg_color(cell, hex(pal->card), LV_STATE_PRESSED);
  see_through(cell);
  return cell;
}

static void launcherCell(lv_obj_t* scr, int app, int place, int top, int height, int size) {
  const Launcher& a = LAUNCHERS[app];
  lv_obj_t* cell = appCell(scr, place, top, height);
  appTile(cell, (104 - size) / 2, 4, size, a.icon);
  caption(cell, a.name, &owlyFont14, -3);
  badge(cell, 72, 2, badgeFor(a.page));
  pressable(cell, onOpen, a.page);
  draggable(cell, {APP, (int8_t)app});
}

static void cardCell(lv_obj_t* scr, int n, int place, int top, int height, int size) {
  lv_obj_t* cell = appCell(scr, place, top, height);
  appIconTile(cell, (104 - size) / 2, 4, n, cardApps[n], size);
  caption(cell, appTitle(cardApps[n]), &owlyFont14, -3, 100);
  pressable(cell, onCardApp, n);
  draggable(cell, {CARD, (int8_t)n});
}

// A folder looks like one: a rounded square with its first four apps inside.
static void groupCell(lv_obj_t* scr, int place, int group) {
  lv_obj_t* cell = appCell(scr, place, 31, 98);
  lv_obj_t* folder = box(cell, 19, 4, 66, 66, pal->raised, 18);
  Spot inside[MOST];
  int n = 0, all = spots(group, inside);
  for (int i = 0; i < all && n < 4; i++, n++) {
    int x = 6 + n % 2 * 30, y = 6 + n / 2 * 30;
    if (inside[i].kind == APP) appTile(folder, x, y, 24, LAUNCHERS[inside[i].index].icon);
    else appIconTile(folder, x, y, inside[i].index, cardApps[inside[i].index], 24);
  }
  caption(cell, layout.name(group).c_str(), &owlyFont14, -3, 100);
  pressable(cell, onGroup, group);
  if (targetCount < PER_PAGE) targets[targetCount++] = {folder, {FOLDER, (int8_t)group}};
}

static void pageDots(lv_obj_t* scr) {
  if (shelves() < 2) return;  // one page needs no dots
  lv_obj_t* dots = box(scr, 80, 226, 160, 14, pal->bg, 0);
  if (wallBackdrop()) lv_obj_set_style_bg_opa(dots, LV_OPA_TRANSP, 0);
  for (int i = 0, x = 80 - (shelves() * 12 + 2) / 2; i < shelves(); i++) {
    box(dots, x, 4, i == shelf ? 14 : 6, 6, i == shelf ? SIGNAL : pal->raised, 3);
    x += i == shelf ? 20 : 12;
  }
  lv_obj_set_ext_click_area(dots, 6);
  pressable(dots, onDots);
}

// ---- the apps as bubbles: all of them, without folders
static bool justOpened = false;
static int bubbleCard(int i) { return i - (CHOICES - 1); }               // its place in cardApps, or below 0
static int bubbleLauncher(int i) { return i < ALL_APPS ? i : i + 1; }  // every one but Apps itself
static uint32_t bubbleLook(int i) {
  BuiltFrom look;
  look.number(pal->bg).number(SIGNAL).number(paperTheme());
  int card = bubbleCard(i);
  if (card < 0) look.number(bubbleLauncher(i)).number(badgeFor(LAUNCHERS[bubbleLauncher(i)].page));
  else look.text(cardApps[card].c_str());
  return look.value;
}
static void bubbleDraw(lv_obj_t* on, int i, int x, int size) {
  int card = bubbleCard(i);
  if (card >= 0) return appIconTile(on, x, x, card, cardApps[card], size);
  const Launcher& a = LAUNCHERS[bubbleLauncher(i)];
  appTile(on, x, x, size, a.icon);
  badge(on, x + size - 22, x, badgeFor(a.page));
}
static String bubbleName(int i) {
  int card = bubbleCard(i);
  return card < 0 ? T(LAUNCHERS[bubbleLauncher(i)].name) : appTitle(cardApps[card]);
}
static void bubbleOpen(int i) {
  int card = bubbleCard(i);
  if (card < 0) openPage(LAUNCHERS[bubbleLauncher(i)].page);
  else runnerOpen(cardApps[card]);
}
static void openMiddle() {
  if (appsBubbles()) bubblesOpenMiddle();
}

// The badges are all that news can change here. A new folder or page asks for its own redraw.
static BuiltFrom appsMade;
static BuiltFrom appsKey() {
  BuiltFrom k;
  return k.number(badgeFor(INBOX)).number(badgeFor(AGENTS));
}
static bool updateApps() { return appsKey() == appsMade; }

static void buildApps(lv_obj_t* scr) {
  appsMade = appsKey();
  endLift();  // whatever was being dragged belonged to the screen that is gone
  targetCount = 0;
  if (appsBubbles()) {
    bubblesBuild(scr, {CHOICES - 1 + cardCount, bubbleLook, bubbleDraw, bubbleName, bubbleOpen}, justOpened);
    justOpened = false;
    return;
  }
  readLayout();
  if (shelf >= shelves()) shelf = 0;
  Spot all[MOST];
  int count = spots(openGroup, all);
  bool inFolder = openGroup >= 0;
  if (inFolder) {
    lv_obj_t* title = box(scr, 8, 28, 304, 30, pal->bg, 10);
    see_through(title);
    label(title, layout.name(openGroup).c_str(), &owlyFont20, pal->text, 6, 2);
    lv_obj_align(label(title, "Rename", &owlyFont14, pal->dim, 0, 0), LV_ALIGN_RIGHT_MID, -8, 0);
    pressable(title, onRename);
  }
  for (int i = 0, n = shelf * PER_PAGE; i < PER_PAGE && n < count; i++, n++) {
    int top = inFolder ? 62 : 31, height = inFolder ? 84 : 98, size = inFolder ? 52 : 66;
    if (all[n].kind == APP) launcherCell(scr, all[n].index, i, top, height, size);
    else if (all[n].kind == CARD) cardCell(scr, all[n].index, i, top, height, size);
    else groupCell(scr, i, all[n].index);
  }
  pageDots(scr);
}

static void enterApps() {
  endLift();
  readLayout();
  justOpened = true;
  shelf = 0;
  openGroup = -1;
  cardCount = scriptApps(cardApps, APP_ICON_SLOTS);
  if (storeReady()) pruneCards();
  appIconsForget();
}

static bool turnsPages() { return !appsBubbles(); }
const App appsApp = {"Apps", buildApps, nullptr, openMiddle, backApps, enterApps, true, turn, turnsPages, 0, 0, updateApps, holding};

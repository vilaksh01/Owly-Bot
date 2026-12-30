// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What every AI agent is doing (Now), how much of each plan is left (Limits), and keys that
// drive the computer (Keys).
#include "apps/agent_detail.h"
#include "apps/apps.h"
#include "net/ble.h"
#include "ui/fonts.h"
#include "core/look/usage_bar.h"
#include "core/settings.h"
#include "hal/saving.h"
#include "core/store.h"
#include "core/state.h"
#include "ui/ui_kit.h"

enum Tab : uint8_t { NOW, LIMITS, KEYS };
static int tab = NOW;

// Running times on screen, moved along every second without a redraw.
static struct {
  lv_obj_t* label;
  int session;
} clocks[MAX_SESSIONS];
static int clockCount = 0;

static void runningTime(lv_obj_t* label_, const Session& s) {
  if (clockCount < MAX_SESSIONS) clocks[clockCount++] = {label_, (int)(&s - st.sessions)};
}

// What the list shows, in its order, so news changes only the words that differ (updateNow).
static struct Shown {
  int session;
  Words name, story, about;
  Words todo;
  lv_obj_t* bar;
} shown[MAX_SESSIONS];
static int shownCount = 0;
static String layout;  // everything that decides which objects there are

static void nothing(lv_obj_t* scr, const char* title, const String& detail) {
  iconTile(scr, 128, 52, 64, pal->raised, Icon::Agents);
  lv_obj_align(label(scr, title, &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 128);
  lv_obj_align(label(scr, detail, &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0, 156);
}

// ---------------------------------------------------------------- now
static void onSession(lv_event_t* e) {
  const Session& open = st.sessions[(int)(intptr_t)lv_event_get_user_data(e)];
  detailOpen(open.conn, open.sid);
  rebuildPage();
}

static void setOpa(void* o, int32_t v) { lv_obj_set_style_opa((lv_obj_t*)o, v, 0); }

// The dot beside a state. It breathes while the agent works.
static void stateDot(lv_obj_t* parent, int x, int y, const Session& s) {
  bool lit = s.state == "running" || sessionCalls(s);
  lv_obj_t* dot = box(parent, x, y, 10, 10, lit ? pal->accent : pal->dim, LV_RADIUS_CIRCLE);
  if (s.state != "running" || saving()) return;
  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, dot);
  lv_anim_set_exec_cb(&a, setOpa);
  lv_anim_set_values(&a, LV_OPA_COVER, LV_OPA_20);
  lv_anim_set_duration(&a, 700);
  lv_anim_set_reverse_duration(&a, 700);
  lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
  lv_anim_start(&a);
}

// The one line that says where a session has got to.
static String story(const Session& s) {
  if (s.sent.length()) return "Sent: " + s.sent;
  if (s.state == "waiting") return s.msg;
  if (s.state == "running") return s.doing.length() ? s.doing : s.task.length() && !cfg.hide ? s.task : "Thinking";
  if (s.reply.length()) return cfg.hide ? String("Open it to read the reply") : s.reply;
  return s.task.length() && !cfg.hide ? s.task : String("Tap for its keys");
}

static String todoText(const Session& s) { return String(s.todoDone) + "/" + s.todoTotal; }
static int todoWidth(const Session& s) { return max(6, min(s.todoDone, s.todoTotal) * 230 / max(1, s.todoTotal)); }

static String heroAbout(const Session& s) {
  String about = s.agent;
  if (s.account.length()) about += " · " + s.account;
  if (s.model.length()) about += " · " + s.model;
  if (s.context >= 0) about += " · " + String(s.context) + "% full";
  if (s.host.length()) about += " · " + s.host;
  return about;
}

static String rowAbout(const Session& s) {
  String about = s.account.length() ? s.account : s.agent;
  if (s.host.length()) about += " · " + s.host;
  return about;
}

static Shown& showing(const Session& s) {
  Shown& now = shown[shownCount < MAX_SESSIONS ? shownCount++ : MAX_SESSIONS - 1];
  now = Shown();
  now.session = &s - st.sessions;
  return now;
}

// The session that matters most, in full.
static void hero(lv_obj_t* list, const Session& s) {
  lv_obj_t* c = card(list, 110);
  lv_obj_set_style_radius(c, 20, 0);
  if (sessionCalls(s)) {  // an accent rim: it is your turn
    lv_obj_set_style_border_width(c, 2, 0);
    lv_obj_set_style_border_color(c, hex(pal->accent), 0);
  }
  lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
  pressable(c, onSession, (int)(&s - st.sessions));
  // Children sit inside the rim, so take its width off the positions.
  int in = sessionCalls(s) ? 2 : 0;
  stateDot(c, 14 - in, 14 - in, s);
  label(c, sessionWord(s), &owlyFont12, s.state == "running" || sessionCalls(s) ? pal->accent : pal->dim, 30 - in,
        11 - in);
  lv_obj_t* time = label(c, sessionElapsed(s), &owlyFont20, pal->text, 0, 0);
  lv_obj_align(time, LV_ALIGN_TOP_RIGHT, -(14 - in), 8 - in);
  runningTime(time, s);
  Shown& now = showing(s);
  now.name.on(label(c, sessionName(s), &owlyFont20, pal->text, 14 - in, 31 - in, 276), &owlyFont20, sessionName(s));
  now.story.on(marquee(label(c, story(s), &owlyFont14, pal->text, 14 - in, 58 - in, 276)), &owlyFont14, story(s));

  if (s.todoTotal > 0) {  // its own to-do list, or else how full its memory is
    box(c, 14 - in, 82 - in, 230, 6, pal->raised, 3);
    if (s.todoDone > 0)
      now.bar = box(c, 14 - in, 82 - in, todoWidth(s), 6, pal->accent, 3);
    lv_obj_t* n = label(c, todoText(s), &owlyFont12, pal->dim, 0, 0);
    now.todo.on(n, &owlyFont12, todoText(s));
    lv_obj_align(n, LV_ALIGN_TOP_RIGHT, -(14 - in), 77 - in);
  }
  now.about.on(label(c, heroAbout(s), &owlyFont12, pal->dim, 14 - in, (s.todoTotal > 0 ? 92 : 85) - in, 276), &owlyFont12,
               heroAbout(s));
}

static void row(lv_obj_t* list, const Session& s) {
  lv_obj_t* c = card(list, 48);
  lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
  pressable(c, onSession, (int)(&s - st.sessions));
  stateDot(c, 14, 19, s);
  Shown& now = showing(s);
  now.name.on(label(c, sessionName(s), &owlyFont14, pal->text, 32, 7, 164), &owlyFont14, sessionName(s));
  now.about.on(label(c, rowAbout(s), &owlyFont12, pal->dim, 32, 27, 164), &owlyFont12, rowAbout(s));
  String state = sessionWord(s);
  lv_obj_t* w = label(c, state, &owlyFont12, sessionCalls(s) ? pal->accent : pal->dim, 0, 0);
  lv_obj_align(w, LV_ALIGN_TOP_RIGHT, -14, 8);
  lv_obj_t* time = label(c, sessionElapsed(s), &owlyFont12, pal->dim, 0, 0);
  lv_obj_align(time, LV_ALIGN_TOP_RIGHT, -14, 27);
  runningTime(time, s);
}

// What is asking for you first, then what is working; a stopped one can wait, it is not doing anything.
static const char* const URGENT[] = {"waiting", "running", "limit", "failed", "done", "idle"};

static void now(lv_obj_t* scr) {
  int total = 0;
  for (auto& s : st.sessions) total += s.used;
  if (!total) {
    bool bridge = false, computer = false;
    for (auto& d : st.devices)
      if (d.used && !d.phone) computer = true, bridge |= d.bridge;
    if (computer && !bridge) return nothing(scr, "One step left", "Run the Owly bridge on your computer");
    return nothing(scr, "No active agents", computer ? "Agent sessions appear here" : "Connect a computer to see agents");
  }
  lv_obj_t* list = makeList(scr, 32, 166);
  bool first = true;
  for (const char* state : URGENT)
    for (auto& s : st.sessions) {
      if (!s.used || s.state != state) continue;
      if (first) hero(list, s);
      else row(list, s);
      first = false;
    }
}

// ---------------------------------------------------------------- limits
static int32_t secondsLeft(uint32_t deadline) { return deadline ? (int32_t)(deadline - millis()) / 1000 : 0; }

static String timeLeft(int32_t s) {
  if (s <= 0) return "";
  if (s >= 86400) return String(s / 86400) + "d " + String(s % 86400 / 3600) + "h";
  if (s >= 3600) return String(s / 3600) + "h " + String(s % 3600 / 60) + "m";
  return String(s / 60) + "m";
}

// One allowance of so many hours: its name, when it starts again, the figure, and a bar under them. The mark on the bar is how
// much of the time has passed: use beyond it runs out before the allowance starts again.
static void meter(lv_obj_t* c, int y, const char* name, int hours, int pct, uint32_t reset) {
  const String left = timeLeft(secondsLeft(reset));
  label(c, name, &owlyFont12, pal->dim, 14, y + 9);
  if (left.length()) label(c, "resets in " + left, &owlyFont12, pal->dim, 74, y + 9, 140);
  lv_obj_t* figure = label(c, pct < 0 ? String("--") : String(pct) + "%", &owlyFont20, pal->text, 0, 0);
  lv_obj_align(figure, LV_ALIGN_TOP_RIGHT, -14, y + 2);
  box(c, 14, y + 29, 276, 7, pal->raised, 3);
  if (pct > 0) box(c, 14, y + 29, max(7, min(pct, 100) * 276 / 100), 7, pct >= 80 ? pal->accent : pal->text, 3);
  int passed = windowPassed(secondsLeft(reset), hours * 3600);
  if (passed >= 0) box(c, 13 + passed * 274 / 100, y + 26, 4, 13, aheadOfTime(pct, passed) ? pal->accent : pal->dim, 2);
}

// For a unit that changes hands: the accounts shown here, and what the card remembers of them.
// A computer that is still signed in announces its account again within half a minute.
static void onForgetAccount(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i >= 0 && i < MAX_USAGE) st.usage[i] = Usage();
  storeUsageChanged();
  storeFlush();
  st.dirty = true;
}

// Limits are only as fresh as the last time the computer sent them. "" while that is recent.
static String limitsAge(const Usage& u) {
  if (!u.limitsMs) return "Out of date";
  uint32_t minutes = (millis() - u.limitsMs) / 60000;
  if (millis() - u.limitsMs <= 10 * 60000) return "";
  return "Read " + (minutes < 60 ? String(minutes) + " min" : String(minutes / 60) + " h") + " ago";
}

// Who is using an account now, in words, and whether an agent is at work with it.
static String accountUse(const Usage& u, bool& working) {
  bool open = false;
  working = false;
  String where = u.host;
  for (auto& s : st.sessions) {
    if (!s.used || s.agent != u.agent || s.account != u.account) continue;
    open = true;
    if (s.state == "running" || s.state == "waiting") working = true;
    if (s.host.length()) where = s.host;
  }
  String use = working ? "Working now" : open ? "Open" : u.host.length() ? "Signed in" : "";
  if (use.length() && where.length()) use += " on " + where;
  return use;
}

static void accountCard(lv_obj_t* list, const Usage& u, String status, bool working) {
  bool known = u.h5 >= 0 || u.d7 >= 0;  // without limits there are no bars to draw
  int body = known ? 122 : 88;
  lv_obj_t* c = card(list, body + 38);  // the last row holds how it stands, and Remove for this account
  lv_obj_t* remove = confirmButton(c, "Remove", "Tap again", 200, body - 2, 96, 34, onForgetAccount, &u - st.usage);
  lv_obj_set_style_bg_color(remove, hex(pal->raised), 0);
  lv_obj_set_ext_click_area(remove, 6);
  lv_obj_set_style_radius(c, 20, 0);

  bool named = u.account.length() && u.account != "default";  // an agent with one account has no name for it
  String agent = u.agent;
  if (agent.length()) agent[0] = toupper(agent[0]);
  label(c, named ? u.account : agent, &owlyFont16, pal->text, 14, 10, 200);
  agent.toUpperCase();
  if (named) lv_obj_align(label(c, agent, &owlyFont12, pal->dim, 0, 0), LV_ALIGN_TOP_RIGHT, -14, 13);
  if (known) {
    bool over = u.h5Reset && (int32_t)(millis() - u.h5Reset) >= 0;
    meter(c, 34, "5 HOURS", 5, over ? 0 : u.h5, over ? 0 : u.h5Reset);
    meter(c, 78, "WEEK", 7 * 24, u.d7, u.d7Reset);
  } else if (u.tokens >= 0) {  // no limits to hand: what it has used is still worth a look
    String used = u.tokens >= 1000000 ? String(u.tokens / 1e6f, 1) + "M" : String(u.tokens / 1000) + "k";
    label(c, used, &lv_font_montserrat_32, pal->text, 14, 34);
    label(c, "tokens in the last 5 hours", &owlyFont12, pal->dim, 14, 72);
  } else {
    label(c, "Limits show after a reply in a terminal", &owlyFont12, pal->dim, 14, 46, 276);
  }
  String age = known ? limitsAge(u) : String();
  if (age.length()) status = age;  // a stale figure says so: the row has room for one thing
  if (!status.length()) return;
  box(c, 14, body + 11, 8, 8, working ? pal->accent : pal->dim, LV_RADIUS_CIRCLE);
  label(c, status, &owlyFont12, working ? pal->text : pal->dim, 28, body + 7, 166);
}

static void limits(lv_obj_t* scr) {
  bool any = false;
  for (auto& u : st.usage) any |= u.used;
  if (!any) return nothing(scr, "No limits yet", "They arrive from the Owly bridge");
  lv_obj_t* list = makeList(scr, 32, 166);
  for (bool first : {true, false})  // the accounts in use come first
    for (auto& u : st.usage) {
      if (!u.used) continue;
      bool working;
      String use = accountUse(u, working);
      if (working == first) accountCard(list, u, use, working);
    }
}

// ---------------------------------------------------------------- keys
// What your computer can be told to do: six large keys to a page.
static int deck = 0;  // page

// With no computer running the bridge there is no list of shortcuts, so a phone or tablet gets what
// Bluetooth can send on its own: media and volume, and on Android Home, Back and its app keys. An
// iPhone takes none of the Android ones from a remote.
struct Key {
  const char* label;
  const char* icon;
  uint16_t usage;
};
static const Key IPHONE_KEYS[] = {{"Play/Pause", "play", 0xCD},       {"Next", "next", 0xB5},          {"Previous", "prev", 0xB6},
                                  {"Volume up", "up", 0xE9},    {"Volume down", "down", 0xEA},   {"Mute", "mute", 0xE2},
                                  {"Brighter", "bright", 0x6F}, {"Dimmer", "dim", 0x70}};
static const Key OTHER_KEYS[] = {{"Home", "home", 0x223},      {"Back", "back", 0x224},       {"Play/Pause", "play", 0xCD},
                                 {"Volume up", "up", 0xE9},    {"Volume down", "down", 0xEA}, {"Mute", "mute", 0xE2},
                                 {"Next", "next", 0xB5},       {"Previous", "prev", 0xB6},    {"Browser", "web", 0x196},
                                 {"Mail", "mail", 0x18A},      {"Calculator", "calc", 0x192}};

// The device the keys drive: the one picked at the top, else the one in use, else one that sent keys.
static uint16_t picked = 0xFFFF;
static const Device* deviceOf(uint16_t conn) {
  for (auto& d : st.devices)
    if (d.used && d.conn == conn) return &d;
  return nullptr;
}
static uint16_t keysConn() {
  if (deviceOf(picked)) return picked;
  if (st.deckOf(st.target)) return st.target;
  for (auto& a : st.decks)
    if (a.count) return a.conn;
  return st.target;
}
static bool iphoneKeys() {
  const Device* d = deviceOf(keysConn());
  return d && d->phone;
}
static bool ownKeys() { return !st.deckOf(keysConn()) && keysConn() != 0xFFFF; }
static int keyCount() {
  if (const Actions* a = st.deckOf(keysConn())) return a->count;
  return ownKeys() ? (iphoneKeys() ? (int)(sizeof(IPHONE_KEYS) / sizeof(*IPHONE_KEYS)) : (int)(sizeof(OTHER_KEYS) / sizeof(*OTHER_KEYS))) : 0;
}
static const Key& ownKey(int i) { return iphoneKeys() ? IPHONE_KEYS[i] : OTHER_KEYS[i]; }

static void onRunAction(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  bool media = ownKeys();
  uint16_t usage = media ? ownKey(i).usage : 0;
  st.target = keysConn();
  if (media) return bleMedia(usage);
  bleAction(("x" + String(i)).c_str());  // the tap itself clicks and buzzes; no banner over the keys
}

static void onNextDevice(lv_event_t*) {
  int at = 0;
  for (int i = 0; i < MAX_DEVICES; i++)
    if (st.devices[i].used && st.devices[i].conn == keysConn()) at = i;
  for (int k = 1; k <= MAX_DEVICES; k++) {
    const Device& d = st.devices[(at + k) % MAX_DEVICES];
    if (d.used) {
      picked = d.conn;
      break;
    }
  }
  rebuildPage();
}

static const char* symbolFor(const String& icon) {
  static const struct {
    const char *name, *symbol;
  } known[] = {{"ok", LV_SYMBOL_OK},         {"stop", LV_SYMBOL_STOP},   {"mode", LV_SYMBOL_LOOP},
               {"play", LV_SYMBOL_PLAY},     {"paste", LV_SYMBOL_PASTE}, {"new", LV_SYMBOL_PLUS},
               {"copy", LV_SYMBOL_COPY},     {"undo", LV_SYMBOL_REFRESH}, {"save", LV_SYMBOL_SAVE},
               {"image", LV_SYMBOL_IMAGE},   {"list", LV_SYMBOL_LIST},   {"edit", LV_SYMBOL_EDIT},
               {"lock", LV_SYMBOL_POWER},    {"eye", LV_SYMBOL_EYE_OPEN}, {"home", LV_SYMBOL_HOME},
               {"keyboard", LV_SYMBOL_KEYBOARD}, {"mail", LV_SYMBOL_ENVELOPE},
               {"folder", LV_SYMBOL_DIRECTORY}, {"calc", "="}, {"code", "</>"},
               {"next", LV_SYMBOL_NEXT},     {"prev", LV_SYMBOL_PREV},   {"up", LV_SYMBOL_VOLUME_MAX},
               {"down", LV_SYMBOL_VOLUME_MID}, {"mute", LV_SYMBOL_MUTE}, {"back", LV_SYMBOL_LEFT}};
  for (auto& k : known)
    if (icon == k.name) return k.symbol;
  return LV_SYMBOL_RIGHT;
}

// What the letters of the font cannot say is drawn: a globe for the browser, a bubble for a chat.
static bool drawnIcon(const String& name, Icon& icon) {
  static const struct {
    const char* name;
    Icon icon;
  } drawn[] = {{"web", Icon::Globe}, {"chat", Icon::Chat}, {"bright", Icon::Sun}, {"dim", Icon::Moon}};
  for (auto& d : drawn)
    if (name == d.name) return icon = d.icon, true;
  return false;
}

static int deckPages() { return max(1, (keyCount() + 5) / 6); }

static void keys(lv_obj_t* scr) {
  if (!keyCount()) return nothing(scr, "No shortcuts", "Run the Owly bridge on your computer");
  if (deck >= deckPages()) deck = 0;
  bool paged = deckPages() > 1;
  int top = 32, h = paged ? 78 : 81;
  if (const Device* d = deviceOf(keysConn())) {  // whose keys these are; with two or more, a touch changes it
    int devices = 0;
    for (auto& x : st.devices) devices += x.used;
    lv_obj_t* bar = button(scr, devices > 1 ? d->name + "  " + LV_SYMBOL_REFRESH : d->name, MARGIN, 30, 304, 28, pal->card, pal->text);
    lv_obj_set_style_text_font(lv_obj_get_child(bar, 0), &owlyFont14, 0);
    lv_obj_set_ext_click_area(bar, 6);
    if (devices > 1) pressable(bar, onNextDevice);
    top = 62, h = paged ? 63 : 66;
  }
  for (int slot = 0; slot < 6; slot++) {
    int i = deck * 6 + slot;
    if (i >= keyCount()) break;
    lv_obj_t* c = box(scr, 8 + (slot % 3) * 103, top + (slot / 3) * (h + 4), 98, h, pal->card, 18);
    lv_obj_set_style_bg_color(c, hex(pal->raised), LV_STATE_PRESSED);
    const Actions* a = st.deckOf(keysConn());
    String icon = a ? a->icon[i] : String(ownKey(i).icon);
    String words = a ? a->label[i] : String(ownKey(i).label);
    uint32_t ink = icon == "stop" ? SIGNAL : pal->text;
    Icon drawn;
    if (drawnIcon(icon, drawn)) glyph(c, 49 - 13, 20 - 13 + 2, 26, ink, drawn);
    else lv_obj_align(label(c, symbolFor(icon), &owlyFont20, ink, 0, 0), LV_ALIGN_CENTER, 0, -12);
    lv_obj_t* name = label(c, words, &owlyFont12, pal->dim, 0, 0, 92);
    lv_obj_set_style_text_align(name, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(name, LV_ALIGN_BOTTOM_MID, 0, -10);
    pressable(c, onRunAction, i);
  }
  if (paged)
    for (int p = 0; p < deckPages(); p++)
      box(scr, 160 - deckPages() * 8 + p * 16 + (p == deck ? -3 : 0), 196, p == deck ? 14 : 6, 4,
          p == deck ? SIGNAL : pal->raised, 2);
}

// A swipe turns the pages of keys; past the ends it goes back, as everywhere.
static bool turnDeck(int direction) {
  if (tab != KEYS) return false;
  int next = deck + direction;
  if (next < 0 || next >= deckPages()) return false;
  deck = next;
  return true;
}

// ---------------------------------------------------------------- the screen
// Everything that decides which objects a tab has, and what is in those that are never changed in place.
static String layoutOf() {
  String k = String(tab);
  auto add = [&k](const String& part) { k += '|', k += part; };
  if (tab == NOW) {
    for (const char* state : URGENT)
      for (auto& s : st.sessions)
        if (s.used && s.state == state)
          add(String((int)(&s - st.sessions)) + s.state + (s.todoTotal > 0) + (s.todoDone > 0) + (s.sinceMs != 0));
    if (k.length() > 1) return k;
    for (auto& d : st.devices) k += d.used ? d.phone ? 'p' : d.bridge ? 'b' : 'c' : '-';  // what to do next
  } else if (tab == LIMITS) {
    for (auto& s : st.sessions)
      if (s.used) add(s.agent + "," + s.account + "," + s.host + "," + (s.state == "running" || s.state == "waiting"));
    for (auto& u : st.usage) {
      if (!u.used) continue;
      add(u.agent + "," + u.account + "," + u.host + "," + u.h5 + "," + u.d7 + "," + u.tokens);
      add(timeLeft(u.h5Reset) + "," + timeLeft(u.d7Reset) + "," + (u.limitsMs ? (int)((millis() - u.limitsMs) / 60000) : -1));
    }
  } else {
    add(String(keysConn()) + "," + deck);
    for (auto& d : st.devices)
      if (d.used) add(String(d.conn) + d.name + d.phone);
    if (const Actions* a = st.deckOf(keysConn()))
      for (int i = 0; i < a->count; i++) add(a->icon[i] + "," + a->label[i]);
  }
  return k;
}

static bool update() {
  if (tab == NOW && detailShowing()) return detailUpdate();
  if (layoutOf() != layout) return false;
  if (tab != NOW) return true;
  for (int i = 0; i < shownCount; i++) {
    Shown& now = shown[i];
    const Session& s = st.sessions[now.session];
    now.name.say(sessionName(s));
    if (now.story.say(story(s))) marquee(now.story.label);
    now.about.say(now.story.label ? heroAbout(s) : rowAbout(s));
    now.todo.say(todoText(s));
    if (now.bar) lv_obj_set_width(now.bar, todoWidth(s));
  }
  return true;
}

static void onTab(lv_event_t* e) {
  tab = (int)(intptr_t)lv_event_get_user_data(e);
  rebuildPage();
}


static void build(lv_obj_t* scr) {
  detailForget();
  clockCount = shownCount = 0;
  layout = "";
  if (tab == NOW && detailShowing()) return detailBuild(scr);  // one session takes the screen
  if (tab == KEYS) keys(scr);
  else if (tab == LIMITS) limits(scr);
  else now(scr);
  static const char* const names[] = {"Now", "Limits", "Keys"};
  bottomTabs(scr, names, 3, tab, onTab);
  layout = layoutOf();  // last: building Keys may have gone back to its first page
}

static void action() {  // forget finished and idle sessions
  for (auto& s : st.sessions)
    if (s.used && (s.state == "done" || s.state == "idle")) s.used = false;
  rebuildPage();
}

static bool backAgents() { return tab == NOW && detailBack(); }

static void tickAgents(uint32_t now) {
  detailTick();
  static uint32_t last = 0;
  if (now - last < 1000) return;
  last = now;
  for (int i = 0; i < clockCount; i++) {
    const Session& s = st.sessions[clocks[i].session];
    if (s.used) lv_label_set_text(clocks[i].label, sessionElapsed(s).c_str());
  }
}

static bool turnsPages() { return tab == KEYS && deckPages() > 1; }

static Tab wanted = NOW;  // by whoever opens the page
static void enter() {
  detailOpen(0, "");
  tab = wanted;
  wanted = NOW;
}
static void openTab(Tab which) {
  if (currentPage() == AGENTS) {  // already here: only the tab changes
    tab = which;
    return rebuildPage();
  }
  wanted = which;
  openPage(AGENTS);
}
void agentsOpenDeck() { openTab(KEYS); }
void agentsOpenLimits() { openTab(LIMITS); }

const App agentsApp = {"Agents", build, tickAgents, action, backAgents, enter, true, turnDeck, turnsPages,
                       BOTTOM - 38, 60, update};  // the keys turn under the finger; the rest stays

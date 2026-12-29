// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "apps/agent_detail.h"

#include <ArduinoJson.h>

#include "apps/apps.h"
#include "net/ble.h"
#include "ui/fonts.h"
#include "core/settings.h"
#include "ui/ui_kit.h"

const char* sessionWord(const Session& s) {
  if (s.state == "running") return "WORKING";
  if (s.state == "waiting") return "NEEDS YOU";
  if (s.state == "done") return "FINISHED";
  if (s.state == "limit") return "LIMIT REACHED";
  if (s.state == "failed") return "STOPPED, ERROR";
  return "IDLE";
}

String sessionName(const Session& s) { return s.project.length() ? s.project : s.msg; }

static bool busy(const Session& s) { return s.state == "running" || s.state == "waiting"; }

String sessionElapsed(const Session& s) {
  if (!s.sinceMs) return "";
  // It can be a millisecond "before" it started, which unsigned arithmetic turns into weeks.
  int32_t ran = (busy(s) ? millis() : s.seenMs) - s.sinceMs;
  uint32_t seconds = ran > 0 ? ran / 1000 : 0;
  char time[16];
  if (seconds >= 3600)
    snprintf(time, sizeof(time), "%luh %02lum", (unsigned long)(seconds / 3600), (unsigned long)(seconds / 60 % 60));
  else
    snprintf(time, sizeof(time), "%lu:%02lu", (unsigned long)(seconds / 60), (unsigned long)(seconds % 60));
  return time;
}

bool sessionCalls(const Session& s) { return s.state == "waiting" || s.state == "limit" || s.state == "failed"; }

namespace {

enum View : uint8_t { SESSION, COMPOSE, READ };
enum Tab : uint8_t { LIVE, FILE_LIST, COMMIT_LIST, ACT };
Tab tab = LIVE;

uint16_t openConn = 0;
String openSid;
View view = SESSION;
// Every line of a chain can be opened and read in full.
const int MAX_NODES = Changes::STEPS + Changes::COMMITS + 1;
String heads[MAX_NODES], bodies[MAX_NODES], readHead, readBody;
int nodes = 0;
lv_obj_t* elapsed = nullptr;   // the running time
// What the open page shows, so news changes only the words that differ (detailUpdate).
struct Link {
  lv_obj_t *row = nullptr, *dot = nullptr;
  Words title, detail, when;
} links[MAX_NODES];
Words headline, todoCount;
lv_obj_t* todoBar = nullptr;
String layout;  // everything that decides which objects there are
// "Stop" asks twice. The page is redrawn with every step the agent takes, so the asking is
// remembered here rather than in the key.
uint32_t armedUntil = 0;
const uint32_t ARMED_MS = 3000, ANSWER_MS = 7000;

bool armed() { return armedUntil && (int32_t)(armedUntil - millis()) > 0; }

const char* const PRESETS[] = {"Run the tests", "Explain what you are doing", "Keep it simple",
                               "Check your work again", "Ask me before big changes"};
const int PRESET_COUNT = sizeof(PRESETS) / sizeof(*PRESETS);

Session* current() {
  if (!openSid.length()) return nullptr;
  for (auto& s : st.sessions)
    if (s.used && s.conn == openConn && s.sid == openSid) return &s;
  for (auto& s : st.sessions)  // the link dropped and came back: same session, new connection
    if (s.used && s.sid == openSid) {
      openConn = s.conn;
      return &s;
    }
  return nullptr;
}

void send(const char* name, const String& text) {
  Session* s = current();
  if (!s) return;
  JsonDocument d;
  d["cmd"] = name;
  d["sid"] = s->sid;
  if (text.length()) d["text"] = text;
  String line;
  serializeJson(d, line);
  bleSend(s->conn, line);
}

void steer(const String& text) {
  Session* s = current();
  if (!s || !text.length()) return;
  send("steer", text);
  s->sent = text;
  view = SESSION;
  tab = LIVE;  // where you see it waiting, and then what comes of it
  rebuildPage();
}

void composer(lv_obj_t* scr) {
  for (int i = 0; i <= PRESET_COUNT; i++) {
    lv_obj_t* tile = box(scr, 8 + (i % 2) * 156, 34 + (i / 2) * 68, 148, 62, pal->card, 16);
    lv_obj_set_style_bg_color(tile, hex(pal->raised), LV_STATE_PRESSED);
    bool own = i == PRESET_COUNT;
    lv_obj_t* text = label(tile, "", &owlyFont14, own ? pal->accent : pal->text, 0, 0);
    lv_obj_set_width(text, 132);
    lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(text, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(text, own ? "Type your own..." : PRESETS[i]);
    lv_obj_center(text);
    pressable(tile, [](lv_event_t* e) {
      int picked = (int)(intptr_t)lv_event_get_user_data(e);
      if (picked == PRESET_COUNT) typeText("Send instruction", "", 160, steer);
      else steer(PRESETS[picked]);
    }, i);
  }
}

// ---------------------------------------------------------------- acting on it
enum Key : uint8_t { STOP, STEER, RECAP, COPY, OPEN, PING };

// Asks the computer for the steps, files and commits. `fresh` forgets the last answer.
void ask(bool fresh) {
  Session* s = current();
  if (!s || s->sid == "desktop") return;
  if (fresh) st.changes = Changes();
  st.changes.conn = s->conn;
  st.changes.sid = s->sid;
  st.changes.askedMs = millis();
  send("changes", "");
}

void onKey(lv_event_t* e) {
  Session* s = current();
  if (!s) return;
  switch ((Key)(intptr_t)lv_event_get_user_data(e)) {
    case STOP:
      if (!busy(*s)) {  // finished: the key dismisses it
        s->used = false;
        openSid = "";
      } else if (!armed()) {
        armedUntil = millis() + ARMED_MS;
      } else {
        armedUntil = 0;
        send("halt", "");
        s->sent = "Stop";
      }
      break;
    case STEER: view = COMPOSE; break;
    case RECAP:
      steer("Briefly: what have you done, and what is left?");
      break;
    case COPY: send("copy", ""); break;
    case OPEN: send("open", ""); break;
    case PING: s->watch = !s->watch; break;
  }
  rebuildPage();
}

// A key that cannot be used stays in its place, faded, so the others never move.
void key(lv_obj_t* parent, int slot, Key what, const char* symbol, const char* name, bool usable, bool lit) {
  lv_obj_t* k = box(parent, (slot % 3) * 103, (slot / 3) * 69, 98, 64, lit ? pal->accent : pal->card, 16);
  uint32_t ink = lit ? PAPER : usable ? pal->text : pal->dim;
  lv_obj_align(label(k, symbol, &owlyFont20, ink, 0, 0), LV_ALIGN_TOP_MID, 0, 9);
  lv_obj_align(label(k, name, &owlyFont12, lit ? PAPER : pal->dim, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -8);
  if (!usable) {
    lv_obj_set_style_opa(k, LV_OPA_40, 0);
    return;
  }
  lv_obj_set_style_bg_color(k, hex(lit ? pal->accent : pal->raised), LV_STATE_PRESSED);
  pressable(k, onKey, what);
}

void actions(lv_obj_t* scr, const Session& s) {
  bool live = busy(s), claude = s.agent == "claude", real = s.sid != "desktop";
  lv_obj_t* keys = box(scr, 8, 62, 304, 133, pal->bg, 0);
  if (live) key(keys, 0, STOP, LV_SYMBOL_STOP, armed() ? "Tap again" : "Stop", claude, armed());
  else key(keys, 0, STOP, LV_SYMBOL_CLOSE, "Dismiss", true, false);
  key(keys, 1, STEER, LV_SYMBOL_EDIT, "Steer", claude && live, false);
  key(keys, 2, RECAP, LV_SYMBOL_REFRESH, "Recap", claude && live, false);
  key(keys, 3, COPY, LV_SYMBOL_COPY, "Copy reply", real && s.reply.length(), false);
  key(keys, 4, OPEN, LV_SYMBOL_DIRECTORY, "Open project", real, false);
  key(keys, 5, PING, LV_SYMBOL_BELL, s.watch ? "Notifying" : "Notify me", live, s.watch);
}

void message(lv_obj_t* scr, const char* title, const String& detail) {
  lv_obj_align(label(scr, title, &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 2);
  lv_obj_align(label(scr, detail, &owlyFont14, pal->dim, 0, 0), LV_ALIGN_CENTER, 0, 32);
}

// ---- how it stands: one line that is on every tab ----
// Working is the usual thing, so the project is enough; anything else is said first.
String standing(const Session& s) {
  return s.state == "running" ? sessionName(s)
         : s.state == "waiting" ? "Needs you · " + sessionName(s)
         : s.state == "done" ? "Finished · " + sessionName(s)
         : s.state == "idle" ? sessionName(s)
                             : "Stopped · " + sessionName(s);
}

String todoText(const Session& s) { return String(s.todoDone) + "/" + s.todoTotal; }
int todoWidth(const Session& s, int full) { return max(6, min(s.todoDone, s.todoTotal) * full / max(1, s.todoTotal)); }

void strip(lv_obj_t* scr, const Session& s) {
  uint32_t mark = sessionCalls(s) || s.state == "running" ? pal->accent : pal->dim;
  box(scr, 12, 39, 8, 8, mark, LV_RADIUS_CIRCLE);
  String what = standing(s);
  headline.on(label(scr, what, &owlyFont14, pal->text, 26, 35, 190), &owlyFont14, what);
  elapsed = label(scr, sessionElapsed(s), &owlyFont14, pal->text, 0, 0);
  lv_obj_align(elapsed, LV_ALIGN_TOP_RIGHT, -12, 35);
  if (s.todoTotal > 0) {
    lv_obj_t* n = label(scr, todoText(s), &owlyFont12, pal->dim, 0, 0);
    lv_obj_align(n, LV_ALIGN_TOP_RIGHT, -60, 36);
    todoCount.on(n, &owlyFont12, todoText(s));
    box(scr, 12, 55, 296, 3, pal->raised, 1);
    if (s.todoDone > 0) todoBar = box(scr, 12, 55, todoWidth(s, 296), 3, pal->accent, 1);
  }
}

// ---- the chain of steps ----
enum Mark : uint8_t { RING, DOT, SOLID, SQUARE, LIT };

// A card as tall as its wrapped text.
void textCard(lv_obj_t* list, const char* title, const String& body, uint32_t colour) {
  lv_obj_t* c = card(list, 40);
  label(c, title, &owlyFont12, pal->dim, 14, 7, 276);
  lv_obj_t* text = label(c, "", &owlyFont14, colour, 14, 24);
  lv_obj_set_width(text, 276);
  lv_label_set_long_mode(text, LV_LABEL_LONG_MODE_WRAP);
  lv_label_set_text(text, body.c_str());
  lv_obj_update_layout(text);
  lv_obj_set_height(c, 33 + lv_obj_get_height(text));
}

void onRead(lv_event_t* e) {
  int i = (int)(intptr_t)lv_event_get_user_data(e);
  if (i < 0 || i >= nodes) return;
  readHead = heads[i];
  readBody = bodies[i];
  view = READ;
  rebuildPage();
}

// What you tapped, whole.
void reader(lv_obj_t* scr) {
  lv_obj_t* list = makeList(scr, 32, 160);
  textCard(list, readHead.c_str(), readBody, pal->text);
  pressable(button(scr, "Close", 8, BOTTOM - 40, 304, 40, pal->raised, pal->text),
            [](lv_event_t*) {
              view = SESSION;
              rebuildPage();
            });
}

uint32_t inkOf(Mark mark) { return mark == LIT ? pal->accent : pal->text; }

void drawMark(lv_obj_t* dot, Mark mark) {
  bool hollow = mark == RING || mark == SQUARE;
  lv_obj_set_style_bg_color(dot, hex(mark == LIT ? pal->accent : mark == SOLID ? pal->text : mark == DOT ? pal->dim : pal->bg), 0);
  lv_obj_set_style_radius(dot, mark == SQUARE ? 2 : LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_border_width(dot, hollow ? 2 : 0, 0);
  if (hollow) lv_obj_set_style_border_color(dot, hex(mark == RING ? pal->accent : pal->text), 0);
}

// What one link says.
struct Step {
  Mark mark;
  String title, detail, when;
};

// What opens when a link is tapped.
void remember(int i, const Step& step) {
  heads[i] = step.when.length() ? step.title + " · " + step.when : step.title;
  bodies[i] = step.detail.length() ? step.detail : step.title;
}

void detailLabel(Link& link, const String& detail) {
  link.detail.on(label(link.row, detail, &owlyFont12, pal->dim, 30, 18, 266), &owlyFont12, detail);
}

// One link: the line it hangs on, its mark, what it was and when.
void node(lv_obj_t* list, const Step& step, bool first, bool last) {
  int h = 34, mid = 10;  // all alike, so the list shows whole rows: four of them
  lv_obj_t* row = box(list, 0, 0, 304, h, pal->bg, 0);
  if (!first) box(row, 13, 0, 2, mid, pal->raised, 0);
  if (!last) box(row, 13, mid, 2, h - mid, pal->raised, 0);
  int size = step.mark == LIT ? 14 : 10;
  lv_obj_t* dot = box(row, 14 - size / 2, mid - size / 2, size, size, pal->bg, LV_RADIUS_CIRCLE);
  drawMark(dot, step.mark);
  lv_obj_t* when = label(row, step.when, &owlyFont12, pal->dim, 0, 0);
  lv_obj_align(when, LV_ALIGN_TOP_RIGHT, -4, 3);
  lv_obj_t* title = label(row, step.title, &owlyFont14, inkOf(step.mark), 30, 1, 228);
  if (nodes >= MAX_NODES) {
    if (step.detail.length()) label(row, step.detail, &owlyFont12, pal->dim, 30, 18, 266);
    return;
  }
  Link& link = links[nodes];
  link = Link();
  link.row = row, link.dot = dot;
  link.when.on(when, &owlyFont12, step.when);
  link.title.on(title, &owlyFont14, step.title);
  if (step.detail.length()) detailLabel(link, step.detail);
  remember(nodes, step);
  lv_obj_set_style_bg_color(row, hex(pal->card), LV_STATE_PRESSED);
  pressable(row, onRead, nodes++);
}

// The same link saying something else. Its mark keeps its size: LIT is only ever the first (see layoutOf).
void relink(int i, const Step& step, Mark before) {
  Link& link = links[i];
  if (step.mark != before) {
    drawMark(link.dot, step.mark);
    lv_obj_set_style_text_color(link.title.label, hex(inkOf(step.mark)), 0);
  }
  link.when.say(step.when);
  link.title.say(step.title);
  if (link.detail.label) link.detail.say(step.detail);
  else if (step.detail.length()) detailLabel(link, step.detail);
  remember(i, step);
}

// What it is doing, newest first. Before the computer has answered, what the session itself
// already told us is shown, so the screen is never empty or waiting.
Step chain[MAX_NODES];

int liveSteps(const Session& s) {
  const char* hidden = "Hidden";
  const Changes& c = st.changes;
  bool working = busy(s);
  int n = 0;
  if (c.loaded && c.steps) {
    for (int i = 0; i < c.steps; i++) {
      const Changes::Step& step = c.flow[i];
      const String& k = step.kind;
      Mark mark = i == 0 && working ? LIT
                  : k == "ask" || k == "wait" ? RING
                  : k == "edit" || k == "done" ? SOLID
                  : k == "run" ? SQUARE : DOT;
      bool words = k == "ask" || k == "done";
      chain[n++] = {mark, step.title, words && cfg.hide ? String(hidden) : step.detail, step.ago};
    }
    return n;
  }
  String now = s.state == "waiting" ? "Needs you: " + s.msg : s.doing.length() ? s.doing : String(sessionWord(s));
  chain[n++] = {working ? LIT : SOLID, now, "", ""};
  for (int i = 1; i >= 0; i--)
    if (s.steps[i].length()) chain[n++] = {DOT, s.steps[i], "", ""};
  if (s.task.length()) chain[n++] = {RING, "Prompt", cfg.hide ? String(hidden) : s.task, ""};
  return n;
}

void liveChain(lv_obj_t* list, const Session& s) {
  if (s.sent.length()) textCard(list, "Sent, waiting for its next step", s.sent, pal->accent);
  if (!busy(s) && s.reply.length()) textCard(list, "Reply", cfg.hide ? String("Hidden") : s.reply, pal->text);
  int n = liveSteps(s);
  for (int i = 0; i < n; i++) node(list, chain[i], i == 0, i == n - 1);
}

void commitChain(lv_obj_t* list, const Changes& c) {
  if (c.files) {
    String lines = c.added || c.removed ? "+" + String(c.added) + " -" + String(c.removed) + " lines" : "";
    node(list, {RING, String(c.files) + (c.files == 1 ? " file not committed" : " files not committed"), lines, ""}, true,
         !c.commits);
  }
  for (int i = 0; i < c.commits; i++) {
    const Changes::Commit& k = c.log[i];
    node(list, {i ? DOT : SOLID, k.subject, k.ref.length() ? k.hash + " · " + k.ref : k.hash, k.ago}, !i && !c.files,
         i == c.commits - 1);
    if (nodes) {  // the subject is too long for a heading: it goes first in the text
      heads[nodes - 1] = k.ago.length() ? "Commit · " + k.ago : String("Commit");
      bodies[nodes - 1] = k.subject + "\n" + bodies[nodes - 1];
    }
  }
}

void fileRows(lv_obj_t* list, const Changes& c) {
  String lines = c.added || c.removed ? "+" + String(c.added) + " -" + String(c.removed) : "";
  if (c.branch.length()) lines += (lines.length() ? " · " : "") + c.branch;
  String head = String(c.files) + (c.files == 1 ? " file changed" : " files changed");
  label(list, lines.length() ? head + " · " + lines : head, &owlyFont12, pal->dim, 0, 0, 304);
  for (int i = 0; i < c.count; i++) {
    const Changes::File& f = c.list[i];
    lv_obj_t* row = card(list, 36);
    bool counted = f.added || f.removed;
    String right = counted ? "+" + String(f.added) + " -" + String(f.removed) : f.kind;
    lv_obj_t* r = label(row, right, &owlyFont12, f.kind == "gone" ? pal->accent : pal->dim, 0, 0);
    lv_obj_align(r, LV_ALIGN_RIGHT_MID, -12, 0);
    label(row, f.name, &owlyFont14, pal->text, 12, 10, counted ? 176 : 232);
  }
  if (c.files > c.count) label(list, String("and ") + (c.files - c.count) + " more", &owlyFont12, pal->dim, 0, 0);
}

void onTab(lv_event_t* e) {
  tab = (Tab)(intptr_t)lv_event_get_user_data(e);
  rebuildPage();
}

void sessionScreen(lv_obj_t* scr, const Session& s) {
  static const char* const names[] = {"Live", "Files", "Commits", "Actions"};
  strip(scr, s);
  bottomTabs(scr, names, 4, tab, onTab);
  if (tab == ACT) return actions(scr, s);
  const Changes& c = st.changes;
  if (tab != LIVE) {
    if (!c.loaded) {
      bool waiting = millis() - c.askedMs < ANSWER_MS;
      return message(scr, waiting ? "Loading..." : "No answer",
                     waiting ? "Asking the computer" : "Is the bridge running?");
    }
    if (tab == FILE_LIST && !c.files)
      return message(scr, c.problem.length() ? "Not a Git repository" : "No changes",
                     c.problem.length() ? "Live still shows the work" : "Working tree clean");
    if (tab == COMMIT_LIST && !c.files && !c.commits) return message(scr, "No commits", "No commits yet");
  }
  lv_obj_t* list = makeList(scr, 62, 137);
  if (tab != FILE_LIST) lv_obj_set_style_pad_row(list, 0, 0);  // links of a chain touch
  lv_obj_set_scroll_snap_y(list, LV_SCROLL_SNAP_START);  // comes to rest on a whole row
  if (tab == LIVE) liveChain(list, s);
  else if (tab == COMMIT_LIST) commitChain(list, c);
  else fileRows(list, c);
}

// Everything that decides which objects the page has, and what is in those that are never changed in place.
String layoutOf(const Session& s) {
  String k = openSid + "|" + view + "|" + tab;
  auto add = [&k](const String& part) { k += '|', k += part; };
  if (view == COMPOSE) return k;
  if (view == READ) return add(readHead), add(readBody), k;
  add(s.state), add(String(s.todoTotal > 0) + (s.todoDone > 0));
  const Changes& c = st.changes;
  if (tab == ACT) {
    add(String(armed()) + s.watch + (s.reply.length() > 0)), add(s.agent);
  } else if (tab == LIVE) {
    add(s.sent), add(busy(s) || !s.reply.length() ? String("") : cfg.hide ? String("Hidden") : s.reply);
    add(String(liveSteps(s)));  // as many links, with the lit one first or not at all, which s.state says
  } else if (!c.loaded) {
    add("asking");
  } else {
    add(c.problem), add(c.branch), add(String(c.files) + "," + c.added + "," + c.removed);
    if (tab == FILE_LIST)
      for (int i = 0; i < c.count; i++)
        add(c.list[i].name + "," + c.list[i].kind + "," + c.list[i].added + "," + c.list[i].removed);
    else
      for (int i = 0; i < c.commits; i++)
        add(c.log[i].hash + "," + c.log[i].subject + "," + c.log[i].ref + "," + c.log[i].ago);
  }
  return k;
}

}  // namespace

bool detailUpdate() {
  Session* s = current();
  if (!s) return false;
  static Mark before[MAX_NODES];
  for (int i = 0; i < nodes; i++) before[i] = chain[i].mark;
  if (layoutOf(*s) != layout) return false;
  if (view != SESSION) return true;
  headline.say(standing(*s));
  todoCount.say(todoText(*s));
  if (todoBar) lv_obj_set_width(todoBar, todoWidth(*s, 296));
  if (tab == LIVE)
    for (int i = 0; i < nodes; i++) relink(i, chain[i], before[i]);
  return true;
}

void detailOpen(uint16_t conn, const String& sid) {
  openConn = conn;
  openSid = sid;
  view = SESSION;
  tab = LIVE;
  armedUntil = 0;
  ask(true);
}

bool detailShowing() { return current() != nullptr; }
void detailForget() {
  elapsed = todoBar = nullptr;
  headline = todoCount = Words();
  layout = "";
}

void detailBuild(lv_obj_t* scr) {
  Session* s = current();
  if (!s) return;
  nodes = 0;
  layout = layoutOf(*s);
  if (view == COMPOSE) composer(scr);
  else if (view == READ) reader(scr);
  else sessionScreen(scr, *s);
}

void detailTick() {
  static uint32_t last = 0, asked = 0, news = 0;
  Session* open = current();
  // The agent said something: fetch the steps now, not at the next round. At most twice a
  // second, since each asking has the computer look at the project.
  if (open && view == SESSION && open->seenMs != news && millis() - asked >= 500) {
    news = open->seenMs;
    asked = millis();
    ask(!(st.changes.sid == open->sid && st.changes.conn == open->conn));
  }
  if (armedUntil && !armed()) {  // it was not confirmed in time
    armedUntil = 0;
    rebuildPage();
  }
  if (millis() - last < 1000) return;
  last = millis();
  Session* s = current();
  if (!s) return;
  // The computer did not answer: say so instead of looking for ever.
  if (view == SESSION && (tab == FILE_LIST || tab == COMMIT_LIST) && !st.changes.loaded &&
      millis() - st.changes.askedMs >= ANSWER_MS && millis() - st.changes.askedMs < ANSWER_MS + 1500)
    rebuildPage();
  // While it is open it follows the agent: ask again every few seconds.
  if (view == SESSION && busy(*s) && millis() - asked >= 4000) {
    asked = millis();
    ask(!(st.changes.sid == s->sid && st.changes.conn == s->conn));
  }
  if (elapsed && view == SESSION) lv_label_set_text(elapsed, sessionElapsed(*s).c_str());
}

bool detailBack() {
  if (!current()) return false;
  if (view != SESSION) view = SESSION;
  else openSid = "";
  return true;
}

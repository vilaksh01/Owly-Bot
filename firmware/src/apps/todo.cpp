// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// To do: tasks, and a reminder on any of them.
#include <time.h>

#include <algorithm>
#include <vector>

#include "apps/apps.h"
#include "core/text/clock_text.h"
#include "core/data/lists.h"
#include "core/text/note_text.h"
#include "core/state.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"
#include "core/lang.h"
#include "core/settings.h"

namespace {

enum View : uint8_t { LIST, ITEM, WHEN };
View view = LIST;
int at = -1;
String words;  // the task on screen is found again by its words: a sync can move it
uint32_t minute = 0;

int chosen() {
  if (at >= 0 && at < todoCount() && words == todoText(at)) return at;
  for (at = 0; at < todoCount(); at++)
    if (words == todoText(at)) return at;
  return at = -1;
}

uint32_t wall() { return st.clockSet ? (uint32_t)time(nullptr) : 0; }

// "Today 6:00 PM", "Fri 9:00 AM", "Late - Yesterday 9:00 AM". Times are kept as local seconds.
String dueWords(uint32_t due) {
  if (!due) return "";
  time_t then = due;
  struct tm t;
  localtime_r(&then, &t);
  int days = (int)(due / 86400) - (int)(wall() / 86400);
  char date[16];
  dateText(date, sizeof(date), days > 1 && days < 7 ? DATE_WEEKDAY : DATE_SHORT, t.tm_wday, t.tm_mday, t.tm_mon, cfg.lang);
  String day = days == 0 ? T("Today") : days == 1 ? T("Tomorrow") : days == -1 ? T("Yesterday") : String(date);
  return (due <= wall() ? T("Overdue") + " - " : String()) + day + " " + timeOfDay(t.tm_hour, t.tm_min);
}

void show(View v) {
  view = v;
  rebuildPage();
}

void added(const String& text) {
  if (!text.length()) return;
  if (!todoAdd(text)) toast("List is full", "Clear completed", SIGNAL);
}
void newTask() { typeText("New task", "", TODO_TEXT - 1, added); }

void renamed(const String& text) {
  int i = chosen();
  if (i < 0 || !text.length()) return;
  todoRename(i, text);
  words = todoText(i);
}

void remind(uint32_t due) {
  int i = chosen();
  if (i >= 0) todoSetDue(i, due);
  show(ITEM);
}

// The next time the clock reads this, today or tomorrow.
uint32_t next(int minutes) {
  uint32_t due = wall() / 86400 * 86400 + minutes * 60;
  return due > wall() ? due : due + 86400;
}

void typedTime(const String& text) {
  if (!text.length()) return;
  int minutes = parseClock(text.c_str());
  if (minutes < 0) return (void)toast("Invalid time", "Try 18:30 or 6pm", SIGNAL);
  if (!wall()) return (void)toast("Clock not set", "Set date and time", SIGNAL);
  remind(next(minutes));
}

// A round tick box with a finger-sized area around it.
void tick(lv_obj_t* row, int i, int height) {
  bool done = todoDone(i);
  lv_obj_t* hit = box(row, 0, 0, 46, height, pal->card, 0);
  lv_obj_set_style_bg_opa(hit, LV_OPA_TRANSP, 0);
  lv_obj_t* ring = box(hit, 11, (height - 26) / 2, 26, 26, done ? pal->dim : pal->card, LV_RADIUS_CIRCLE);
  lv_obj_set_style_border_width(ring, done ? 0 : 2, 0);
  lv_obj_set_style_border_color(ring, hex(pal->dim), 0);
  if (done) lv_obj_center(label(ring, LV_SYMBOL_OK, &owlyFont12, pal->card, 0, 0));
  pressable(hit, [](lv_event_t* e) {
    todoToggle((int)(intptr_t)lv_event_get_user_data(e));
    rebuildPage();
  }, i);
}

void tasks(lv_obj_t* scr) {
  if (!todoCount()) {
    iconTile(scr, 128, 42, 64, pal->raised, Icon::Check);
    lv_obj_align(label(scr, "No tasks", &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 116);
    pressable(button(scr, "New task", 60, 150, 200, 44, SIGNAL, PAPER), [](lv_event_t*) { newTask(); });
    return;
  }
  lv_obj_t* list = makeList(scr);
  lv_obj_t* fresh = card(list, 44);
  lv_obj_center(label(fresh, LV_SYMBOL_PLUS "  New task", &owlyFont16, SIGNAL, 0, 0));
  pressable(fresh, [](lv_event_t*) { newTask(); });

  std::vector<int> order;
  for (int i = 0; i < todoCount(); i++) order.push_back(i);
  auto rank = [](int i) -> uint64_t {  // soonest reminder, then as written, then what is done
    if (todoDone(i)) return 3ull << 32;
    return todoDue(i) ? (1ull << 32) | todoDue(i) : 2ull << 32;
  };
  std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return rank(a) < rank(b); });

  bool anyDone = false;
  for (int i : order) {
    bool done = todoDone(i), timed = todoDue(i) && !done;
    anyDone |= done;
    int height = timed ? 54 : 48;
    lv_obj_t* row = card(list, height);
    lv_obj_t* text = label(row, todoText(i), &owlyFont16, done ? pal->dim : pal->text, 50, timed ? 8 : 15, 244);
    if (done) lv_obj_set_style_text_decor(text, LV_TEXT_DECOR_STRIKETHROUGH, 0);
    if (timed) label(row, dueWords(todoDue(i)), &owlyFont12, todoDue(i) <= wall() ? SIGNAL : pal->dim, 50, 32, 244);
    pressable(row, [](lv_event_t* e) {
      at = (int)(intptr_t)lv_event_get_user_data(e);
      words = todoText(at);
      show(ITEM);
    }, i);
    tick(row, i, height);
  }
  if (anyDone) {
    lv_obj_t* row = card(list, 44);
    lv_obj_set_style_bg_opa(row, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    confirmButton(row, "Clear completed", "Tap again", 72, 0, 160, 44, [](lv_event_t*) {
      todoClearDone();
      rebuildPage();
    });
  }
}

lv_obj_t* choice(lv_obj_t* scr, int i, int y, int h, const char* name) {
  lv_obj_t* t = box(scr, 8 + (i % 2) * 156, y, 148, h, pal->card, 14);
  lv_obj_set_style_bg_color(t, hex(pal->raised), LV_STATE_PRESSED);
  if (paperTheme()) {
    lv_obj_set_style_border_width(t, 1, 0);
    lv_obj_set_style_border_color(t, hex(pal->text), 0);
  }
  lv_obj_center(label(t, name, &owlyFont14, pal->text, 0, 0));
  return t;
}

void item(lv_obj_t* scr) {
  int i = chosen();
  lv_obj_t* sheet = box(scr, 8, 32, 304, 80, pal->card, 14);  // the whole task, however long
  lv_obj_set_scrollable(sheet, true);
  lv_obj_set_clickable(sheet, true);
  lv_obj_set_gesture_bubble(sheet, true);
  lv_obj_set_scroll_dir(sheet, LV_DIR_VER);
  lv_obj_t* text = label(sheet, todoText(i), &owlyFont16, pal->text, 12, 10);
  lv_obj_set_width(text, 280);
  String due = todoDone(i) ? String("Done") : todoDue(i) ? dueWords(todoDue(i)) : String("No reminder");
  label(scr, due, &owlyFont14, todoDue(i) && !todoDone(i) && todoDue(i) <= wall() ? SIGNAL : pal->dim, 14, 120, 292);

  pressable(choice(scr, 0, 140, 46, todoDone(i) ? "Mark as not done" : "Mark as done"), [](lv_event_t*) {
    int task = chosen();
    if (task >= 0) todoToggle(task);
    show(LIST);
  });
  pressable(choice(scr, 1, 140, 46, "Remind me"), [](lv_event_t*) { show(WHEN); });
  pressable(choice(scr, 2, 191, 46, "Edit"), [](lv_event_t*) {
    int task = chosen();
    if (task >= 0) typeText("Task", todoText(task), TODO_TEXT - 1, renamed);
  });
  lv_obj_t* gone = confirmButton(scr, "Delete", "Tap again", 164, 191, 148, 46, [](lv_event_t*) {
    int task = chosen();
    if (task >= 0) todoRemove(task);
    show(LIST);
  });
  lv_obj_set_style_radius(gone, 14, 0);
}

void when(lv_obj_t* scr) {
  static const char* const NAMES[] = {"In 10 minutes", "In 1 hour",    "In 3 hours",  "At 6 PM",
                                      "At 9 AM",       "In a week",    "Custom time", "No reminder"};
  for (int i = 0; i < 8; i++)
    pressable(choice(scr, i, 33 + (i / 2) * 51, 47, NAMES[i]), [](lv_event_t* e) {
      int pick = (int)(intptr_t)lv_event_get_user_data(e);
      if (pick == 7) return remind(0);
      if (pick == 6) return typeText("Time, like 18:30", "", 8, typedTime);
      if (!wall()) return (void)toast("Clock not set", "Set date and time", SIGNAL);
      const uint32_t now = wall() / 60 * 60 + 60;  // round up to a whole minute
      remind(pick == 0   ? now + 10 * 60
             : pick == 1 ? now + 3600
             : pick == 2 ? now + 3 * 3600
             : pick == 3 ? next(18 * 60)
             : pick == 4 ? next(9 * 60)
                      : now + 7 * 86400);
    }, i);
}

void build(lv_obj_t* scr) {
  if (view != LIST && chosen() < 0) view = LIST;
  if (view == ITEM) item(scr);
  else if (view == WHEN) when(scr);
  else tasks(scr);
}

void refresh(uint32_t now) {  // "Today" and "Late" move with the clock
  if (view == LIST && now / 60000 != minute) {
    minute = now / 60000;
    rebuildPage();
  }
}

bool back() {
  if (view == LIST) return false;
  view = view == WHEN ? ITEM : LIST;
  return true;
}

void enter() {
  view = LIST;
  minute = millis() / 60000;
}

}  // namespace

const App todoApp = {"To-do", build, refresh, newTask, back, enter, false};

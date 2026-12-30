// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Notes: short Markdown files. Read them whole, change them a line at a time.
#include <time.h>

#include "apps/apps.h"
#include "core/text/clock_text.h"
#include "core/data/notes.h"
#include "core/text/script_text.h"
#include "core/state.h"
#include "core/store.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"
#include "core/lang.h"
#include "core/settings.h"

namespace {

const int TYPED = 200;  // the longest line the keyboard takes

bool reading = false;
String open;
char heading[48] = "Notes";
Lines lines;
bool readable = true;  // false: the card did not give us the note, so nothing may be saved over it
int typingAt = -1;     // -1: a new line at the end

void list_() {
  reading = false;
  strlcpy(heading, "Notes", sizeof(heading));
}

void read(const String& name) {
  open = name;
  reading = true;
  strlcpy(heading, name.substring(0, name.length() - 3).c_str(), sizeof(heading));
}

void save() {
  if (!noteWrite(open, joinLines(lines))) toast("Not saved", lines.empty() ? "Check the card" : "Too long, or check the card", SIGNAL);
}

void typedNew(const String& text) {
  if (!text.length()) return;
  String name = noteFreeName(text.c_str());
  if (!noteWrite(name, std::string(text.c_str()) + "\n")) return (void)toast("Not saved", "Check the card", SIGNAL);
  read(name);
}
void newNote() {
  if (!storeReady()) return (void)toast("No card", "Notes need one", SIGNAL);
  typeText("New note", "", TYPED, typedNew);
}

void typedLine(const String& text) {
  if (!readable) return (void)toast("Not saved", "Check the card", SIGNAL);
  if (typingAt < 0) {
    if (!text.length()) return;
    lines.push_back(text.c_str());
  } else if (typingAt < (int)lines.size()) {
    if (text.length()) lines[typingAt] = text.c_str();
    else lines.erase(lines.begin() + typingAt);  // emptied: the line goes
  }
  save();
}

void addLine() {
  typingAt = -1;
  typeText("Add a line", "", TYPED, typedLine);
}

void reader(lv_obj_t* scr) {
  std::string text;
  readable = noteRead(open, text);
  lines = splitLines(text);
  lv_obj_t* page = makeList(scr, 30, 160);
  lv_obj_set_style_pad_row(page, 2, 0);
  for (int i = 0; i < (int)lines.size(); i++) {
    lv_obj_t* row = box(page, 0, 0, 304, LV_SIZE_CONTENT, pal->card, 8);  // as tall as its words
    lv_obj_set_style_min_height(row, lines[i].empty() ? 12 : 30, 0);
    lv_obj_set_style_pad_ver(row, 6, 0);
    lv_obj_t* words = label(row, lines[i].c_str(), &owlyFont16, pal->text, 10, 0);
    lv_obj_set_width(words, 284);
    pressable(row, [](lv_event_t* e) {
      typingAt = (int)(intptr_t)lv_event_get_user_data(e);
      if (typingAt >= (int)lines.size()) return;
      if (lines[typingAt].size() > TYPED) return (void)toast("Long line", "Edit it on the computer", SIGNAL);
      typeText("Line", lines[typingAt].c_str(), TYPED, typedLine);
    }, i);
  }
  if (lines.empty()) {
    lv_obj_t* row = box(page, 0, 0, 304, 40, pal->bg, 0);
    lv_obj_center(label(row, readable ? "Empty" : "Could not read it", &owlyFont16, pal->dim, 0, 0));
  }
  lv_obj_t* add = button(scr, "Add line", 8, BOTTOM - 42, 148, 42, pal->raised, pal->text);
  if (readable) pressable(add, [](lv_event_t*) { addLine(); });
  else lv_obj_set_style_opa(add, LV_OPA_40, 0);
  confirmButton(scr, "Delete", "Tap again", 164, BOTTOM - 42, 148, 42, [](lv_event_t*) {
    if (!noteDelete(open)) return (void)toast("Not deleted", "Check the card", SIGNAL);
    list_();
    rebuildPage();
  });
}

void notes(lv_obj_t* scr) {
  static std::vector<NoteFile> found;
  lv_obj_t* list = makeList(scr);
  lv_obj_t* fresh = card(list, 44);
  lv_obj_center(label(fresh, LV_SYMBOL_PLUS "  New note", &owlyFont16, SIGNAL, 0, 0));
  pressable(fresh, [](lv_event_t*) { newNote(); });
  found = noteList();
  for (int i = 0; i < (int)found.size(); i++) {
    String when = "";
    if (time_t t = found[i].at) {
      struct tm local;
      localtime_r(&t, &local);
      if (local.tm_year > 100) {
        char date[12];
        dateText(date, sizeof(date), DATE_SHORT, local.tm_wday, local.tm_mday, local.tm_mon, cfg.lang);
        when = String(date) + "  " + timeOfDay(local.tm_hour, local.tm_min);
      }
    }
    navRow(list, Icon::Text, pal->raised, found[i].name.substring(0, found[i].name.length() - 3), when,
           [](lv_event_t* e) {
             int picked = (int)(intptr_t)lv_event_get_user_data(e);
             if (picked < (int)found.size()) read(found[picked].name);
             rebuildPage();
           }, i);
  }
  navRow(list, Icon::Mic, pal->raised, "Voice notes", "", [](lv_event_t*) { openPage(RECORDER); });
}

void build(lv_obj_t* scr) {
  if (reading && !noteExists(open)) list_();
  if (reading) reader(scr);
  else notes(scr);
}

void action() {
  if (reading) addLine();
  else newNote();
}

bool back() {
  if (!reading) return false;
  list_();
  return true;
}

void enter() { list_(); }

}  // namespace

const App notesApp = {heading, build, nullptr, action, back, enter, false};

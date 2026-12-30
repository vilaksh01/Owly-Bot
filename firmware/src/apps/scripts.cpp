// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Scripts: write, change, delete and run the Lua scripts on the card, on the device itself.
// The same files can be edited from the web page.
#include "apps/apps.h"
#include "core/state.h"
#include "core/store.h"
#include "script/library.h"
#include "script/script.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"

namespace {

enum View : uint8_t { BROWSE, EDIT, ADD, MORE, RUNNING };
View view = BROWSE, after = BROWSE;  // `after`: where the output view goes back to
char heading[26] = "Scripts";        // the header: the script's name while you are in it

String names[24];
String file;       // the script being edited
Lines lines;       // as it is on the card
Lines before;      // one step back
bool canUndo = false;
bool readable = true;  // false: the card did not give us the file, so nothing may be saved over it
std::string mine;  // what was last read or written here, to notice a change from the web page
int chosen = 0;    // the selected line
int bad = 0;       // the line Lua objects to, 1 for the first; 0 if none
String problem;    // and what it says

// The editor draws only the rows that can be seen, so a long script costs no more than a short one.
const int ROW = 28, ROWS = 7, TOP = 50, TALL = 5 * ROW;
struct Row {
  lv_obj_t *back, *number, *text;
  int line;
} rows[ROWS];
lv_obj_t* sheet = nullptr;
int scrolledTo = 0;
bool reveal = false;  // bring the selected line into view on the next tick

lv_obj_t* out = nullptr;
String shown;
bool wasRunning = false;

void named(const String& title) { strlcpy(heading, title.c_str(), sizeof(heading)); }
void browse() {
  view = BROWSE;
  named("Scripts");
}

void check() {
  std::string text = joinLines(lines), what;
  String said = scriptCheck(file, text.data(), text.size());
  bad = errorLine(std::string(said.c_str()), file.c_str(), what);
  problem = bad ? String(what.c_str()) : said;
}

void reload() {
  readable = libraryLoad(file, lines);
  std::string text = joinLines(lines);
  if (text != mine) canUndo = false, mine = text;
  chosen = constrain(chosen, 0, max(0, (int)lines.size() - 1));
}

void commit(Lines next) {
  if (!readable) return (void)toast("Not saved", "Check the card", SIGNAL);
  if (!next.empty() && bundledMarker(next[0])) next[0] = "-- changed on Owly";  // now yours to keep
  if (!librarySave(file, next)) {
    toast("Not saved", "Check the card", SIGNAL);
    return;
  }
  before = lines;
  canUndo = true;
  lines = next;
  mine = joinLines(lines);
  chosen = constrain(chosen, 0, max(0, (int)lines.size() - 1));
  check();
  reveal = true;
  rebuildPage();
}

void open(const String& name) {
  file = name;
  chosen = scrolledTo = 0;
  mine.clear();
  reload();
  canUndo = false;
  check();
  view = EDIT;
  named(scriptTitle(file.c_str()).c_str());
  reveal = true;
  rebuildPage();
}

void watch() {  // the output screen, named after what is running
  view = RUNNING;
  named(scriptTitle(scriptName().c_str()).c_str());
}

void run(View from) {
  if (scriptRunning() && !scriptInBackground()) return (void)toast("Busy", "Another script is running", SIGNAL);
  if (!scriptRun(file)) return (void)toast("Could not start", file, SIGNAL);
  after = from;
  watch();
  rebuildPage();
}

// Back from the output: if the run failed on a line, that line is selected.
void leaveOutput() {
  view = after;
  if (view != EDIT) return browse();
  reload();
  check();
  std::string what;
  int line = errorLine(std::string(scriptLog().c_str()), file.c_str(), what);
  if (line) bad = line, problem = what.c_str(), chosen = constrain(line - 1, 0, max(0, (int)lines.size() - 1));
  reveal = true;
}

// ---------------------------------------------------------------- changing lines
int typingAt = 0;

void insert(const Lines& added) {
  Lines next = lines;
  int at = next.empty() ? 0 : chosen + 1;
  next.insert(next.begin() + at, added.begin(), added.end());
  chosen = at;
  view = EDIT;
  commit(next);
}

std::string nextIndent() { return lines.empty() ? std::string() : indentAfter(lines[chosen]); }

void typeNewLine() {
  view = EDIT;
  typeText("New line", nextIndent().c_str(), 200, [](const String& s) { insert({std::string(s.c_str())}); }, true);
  rebuildPage();
}

void editChosen() {
  if (lines.empty()) return typeNewLine();
  typingAt = chosen;
  typeText("Line", lines[chosen].c_str(), 200,
           [](const String& s) {
             Lines next = lines;
             if (typingAt >= (int)next.size() || next[typingAt] == s.c_str()) return;
             next[typingAt] = s.c_str();
             commit(next);
           },
           true);
}

void removeChosen() {
  if (lines.empty()) return;
  Lines next = lines;
  next.erase(next.begin() + chosen);
  commit(next);
}

// ---------------------------------------------------------------- the editor
void place() {
  if (!sheet) return;
  int first = max(0, (int)lv_obj_get_scroll_y(sheet) / ROW);
  for (int k = 0; k < ROWS; k++) {
    Row& r = rows[k];
    int i = first + k;
    r.line = i;
    lv_obj_set_hidden(r.back, i >= (int)lines.size());
    if (i >= (int)lines.size()) continue;
    bool selected = i == chosen, wrong = i == bad - 1;
    lv_obj_set_y(r.back, i * ROW);
    lv_obj_set_style_bg_opa(r.back, selected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    // a filled number marks the wrong line: colour alone does not show on e-paper
    lv_obj_set_style_text_color(r.number, hex(wrong ? PAPER : pal->dim), 0);
    lv_obj_set_style_bg_color(r.number, hex(SIGNAL), 0);
    lv_obj_set_style_bg_opa(r.number, wrong ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(r.number, 4, 0);
    lv_label_set_text(r.number, String(i + 1).c_str());

    size_t start = lines[i].find_first_not_of(" \t");
    const char* words = start == std::string::npos ? "" : lines[i].c_str() + start;
    int x = 36 + min(indentOf(lines[i]), 16) * 5;
    lv_label_set_long_mode(r.text, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_x(r.text, x);
    lv_obj_set_width(r.text, 310 - x);
    lv_obj_set_style_text_color(r.text, hex(wrong ? SIGNAL : strncmp(words, "--", 2) ? pal->text : pal->dim), 0);
    lv_obj_update_layout(r.text);  // the dots are placed by the size in force when the text is set
    lv_label_set_text(r.text, words);
    if (selected && textWidth(words, &owlyFont14) > 310 - x) marquee(r.text);  // the chosen one reads itself out
  }
}

void onScroll(lv_event_t* e) {
  int y = lv_obj_get_scroll_y(sheet);
  if (lv_event_get_code(e) == LV_EVENT_SCROLL_END && y > 0 && y % ROW)
    return (void)lv_obj_scroll_to_y(sheet, (y + ROW / 2) / ROW * ROW, LV_ANIM_ON);  // rests on a whole line
  scrolledTo = y;
  place();
}

void onRow(lv_event_t* e) {
  int line = rows[(int)(intptr_t)lv_event_get_user_data(e)].line;
  if (line == chosen) return editChosen();  // a second tap changes it
  chosen = line;
  place();
}

void tool(lv_obj_t* scr, int slot, const char* name, bool usable, uint32_t fill, uint32_t ink, lv_event_cb_t pressed) {
  const int LEFT[] = {MARGIN, 68, 128, 196, 256, 320 - MARGIN + 4};  // the middle one is wider, for "Delete"
  lv_obj_t* b = box(scr, LEFT[slot], BOTTOM - 41, LEFT[slot + 1] - LEFT[slot] - 4, 41, fill, 20);
  if (paperTheme()) {
    lv_obj_set_style_border_width(b, 1, 0);
    lv_obj_set_style_border_color(b, hex(pal->text), 0);
  }
  lv_obj_center(label(b, name, &owlyFont14, ink, 0, 0));
  if (!usable) return (void)lv_obj_set_style_opa(b, LV_OPA_40, 0);
  pressable(b, pressed);
}

void editor(lv_obj_t* scr) {
  reload();
  if (problem.length()) {
    String words = bad ? "Line " + String(bad) + ": " + problem : problem;
    marquee(label(scr, words, &owlyFont14, SIGNAL, 12, 31, 296));
  } else {
    String count = String((int)lines.size()) + (lines.size() == 1 ? " line" : " lines");
    label(scr, count, &owlyFont12, pal->dim, 12, 33);
  }

  sheet = box(scr, 0, TOP, 320, TALL, pal->bg, 0);
  lv_obj_set_scrollable(sheet, true);
  lv_obj_set_clickable(sheet, true);
  lv_obj_set_gesture_bubble(sheet, true);
  lv_obj_set_scroll_dir(sheet, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(sheet, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_t* height = box(sheet, 0, 0, 1, max(TALL, (int)lines.size() * ROW), pal->bg, 0);  // what there is to scroll
  lv_obj_set_style_bg_opa(height, LV_OPA_TRANSP, 0);
  for (int k = 0; k < ROWS; k++) {
    Row& r = rows[k];
    r.back = box(sheet, 4, 0, 312, ROW, pal->card, 8);
    r.number = label(r.back, "", &owlyFont12, pal->dim, 0, 7);
    lv_obj_set_width(r.number, 24);
    lv_obj_set_style_text_align(r.number, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_style_pad_right(r.number, 4, 0);  // room inside the badge
    r.text = label(r.back, "", &owlyFont14, pal->text, 36, 5, 270);
    pressable(r.back, onRow, k);
  }
  lv_obj_add_event_cb(sheet, onScroll, LV_EVENT_SCROLL, nullptr);
  lv_obj_add_event_cb(sheet, onScroll, LV_EVENT_SCROLL_END, nullptr);
  lv_obj_update_layout(sheet);
  lv_obj_scroll_to_y(sheet, scrolledTo, LV_ANIM_OFF);
  place();
  if (lines.empty())
    lv_obj_align(label(scr, readable ? "No lines. Tap Add." : "Could not read it", &owlyFont16, pal->dim, 0, 0),
                 LV_ALIGN_CENTER, 0, 0);

  bool any = !lines.empty();
  tool(scr, 0, "Edit", any, pal->raised, pal->text, [](lv_event_t*) { editChosen(); });
  tool(scr, 1, "Add", readable, pal->raised, pal->text, [](lv_event_t*) { view = ADD, rebuildPage(); });
  tool(scr, 2, "Delete", any, pal->raised, pal->text, [](lv_event_t*) { removeChosen(); });
  tool(scr, 3, "More", readable, pal->raised, pal->text, [](lv_event_t*) { view = MORE, rebuildPage(); });
  tool(scr, 4, "Run", any, SIGNAL, PAPER, [](lv_event_t*) { run(EDIT); });
}

// ---------------------------------------------------------------- ready-made lines
struct Snippet {
  const char *name, *line, *close;
};
const Snippet SNIPPETS[] = {
    {"Type a line", nullptr, nullptr},
    {"Show a message", "owly.show(\"Title\", \"Hello\")", nullptr},
    {"Print", "print(\"Hello\")", nullptr},
    {"Beep", "owly.tone(880, 200)", nullptr},
    {"Buzz", "owly.buzz(200)", nullptr},
    {"Side lights", "owly.light(0xFF5A1F, 1000)", nullptr},
    {"Wait 1 second", "owly.wait(1000)", nullptr},
    {"Play or pause", "owly.media(\"play\")", nullptr},
    {"Repeat", "for i = 1, 5 do", "end"},
    {"If battery low", "if owly.battery() < 20 then", "end"},
};

void onSnippet(lv_event_t* e) {
  const Snippet& s = SNIPPETS[(int)(intptr_t)lv_event_get_user_data(e)];
  if (!s.line) return typeNewLine();
  std::string indent = nextIndent();
  Lines added = {indent + s.line};
  if (s.close) added.push_back(indent + s.close);
  insert(added);
}

lv_obj_t* tile(lv_obj_t* scr, int i, int y, int h, const char* name, uint32_t ink) {
  lv_obj_t* t = box(scr, 8 + (i % 2) * 156, y, 148, h, pal->card, 14);
  lv_obj_set_style_bg_color(t, hex(pal->raised), LV_STATE_PRESSED);
  lv_obj_center(label(t, name, &owlyFont14, ink, 0, 0));
  return t;
}

void adder(lv_obj_t* scr) {
  for (int i = 0; i < (int)(sizeof(SNIPPETS) / sizeof(*SNIPPETS)); i++)
    pressable(tile(scr, i, 32 + (i / 2) * 40, 37, SNIPPETS[i].name, i ? pal->text : pal->accent), onSnippet, i);
}

// ---------------------------------------------------------------- the rest
void move(int by) {
  int to = chosen + by;
  if (to < 0 || to >= (int)lines.size()) return;
  Lines next = lines;
  std::swap(next[chosen], next[to]);
  chosen = to;
  view = EDIT;
  commit(next);
}

void rename() {
  typeText("New name", scriptTitle(file.c_str()).c_str(), 24, [](const String& s) {
    String to = scriptFileName(s.c_str()).c_str();
    if (!to.length() || to == file) return;
    if (!libraryRename(file, to)) return (void)toast("Not renamed", "That name is taken", SIGNAL);
    file = to;
    view = EDIT;
    named(scriptTitle(file.c_str()).c_str());
    check();
    rebuildPage();
  });
}

void more(lv_obj_t* scr) {
  struct Choice {
    const char* name;
    bool usable;
    lv_event_cb_t pressed;
  };
  bool any = !lines.empty();
  const Choice choices[] = {
      {"Undo", canUndo, [](lv_event_t*) { view = EDIT, commit(before); }},
      {"Copy line", any, [](lv_event_t*) { insert({lines[chosen]}); }},
      {"Move up", chosen > 0, [](lv_event_t*) { move(-1); }},
      {"Move down", chosen + 1 < (int)lines.size(), [](lv_event_t*) { move(1); }},
      {"Rename", true, [](lv_event_t*) { rename(); }},
      {scriptIsStartup(file) ? "At start: on" : "At start: off", true,
       [](lv_event_t*) {
         scriptSetStartup(scriptIsStartup(file) ? String() : file);
         rebuildPage();
       }},
  };
  for (int i = 0; i < 6; i++) {
    lv_obj_t* t = tile(scr, i, 32 + (i / 2) * 50, 46, choices[i].name, pal->text);
    if (choices[i].usable) pressable(t, choices[i].pressed);
    else lv_obj_set_style_opa(t, LV_OPA_40, 0);
  }
  lv_obj_t* gone = confirmButton(scr, "Delete script", "Tap again", 8, 182, 304, 46, [](lv_event_t*) {
    if (scriptIsStartup(file)) scriptSetStartup("");
    if (!libraryRemove(file)) return (void)toast("Not deleted", "Check the card", SIGNAL);
    browse();
    rebuildPage();
  });
  lv_obj_set_style_radius(gone, 14, 0);  // the same corners as the tiles beside it
}

void onNamed(const String& typed) {
  String name = scriptFileName(typed.c_str()).c_str();
  if (!name.length()) return (void)toast("Not created", "Use letters or numbers", SIGNAL);
  if (!libraryExists(name)) {
    Lines start = {std::string("-- ") + scriptTitle(name.c_str()), "print(\"Hello\")"};
    if (!librarySave(name, start)) return (void)toast("Not created", "Check the card", SIGNAL);
  }
  open(name);
  chosen = lines.size() > 1 ? 1 : 0;
}

void scripts(lv_obj_t* scr) {
  if (!storeReady()) {
    iconTile(scr, 128, 70, 64, pal->raised, Icon::Code);
    lv_obj_align(label(scr, "No SD card", &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 34);
    return;
  }
  int n = scriptList(names, 24);
  lv_obj_t* list = makeList(scr);
  lv_obj_t* fresh = card(list, 50);
  lv_obj_center(label(fresh, LV_SYMBOL_PLUS "  New script", &owlyFont16, SIGNAL, 0, 0));
  pressable(fresh, [](lv_event_t*) { typeText("Name your script", "", 24, onNamed); });
  for (int i = 0; i < n; i++) {
    lv_obj_t* c = card(list, 50);
    iconTile(c, 8, 9, 32, pal->raised, Icon::Code);
    label(c, scriptTitle(names[i].c_str()).c_str(), &owlyFont16, pal->text, 50, 15, 186);
    lv_obj_t* play = box(c, 244, 3, 56, 44, pal->raised, 14);
    lv_obj_center(label(play, LV_SYMBOL_PLAY, &owlyFont16, SIGNAL, 0, 0));
    pressable(c, [](lv_event_t* e) { open(names[(int)(intptr_t)lv_event_get_user_data(e)]); }, i);
    pressable(play, [](lv_event_t* e) {
      file = names[(int)(intptr_t)lv_event_get_user_data(e)];
      run(BROWSE);
    }, i);
  }
}

// Short output reads from the top; once it is longer than the card, the newest line stays in view.
void settle() {
  lv_obj_update_layout(out);
  bool fits = lv_obj_get_height(out) <= lv_obj_get_height(lv_obj_get_parent(out));
  lv_obj_align(out, fits ? LV_ALIGN_TOP_LEFT : LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

void output(lv_obj_t* scr) {
  wasRunning = scriptRunning();
  lv_obj_t* c = box(scr, 8, 32, 304, 156, pal->card, 16);
  shown = scriptLog();
  int line = lv_font_get_line_height(&owlyFont14);
  lv_obj_t* window = box(c, 10, 8, 284, 140 / line * line, pal->card, 0);  // whole lines only, never half of one
  out = label(window, shown.length() ? shown : String("Running..."), &owlyFont14, pal->text, 0, 0);
  lv_obj_set_width(out, 284);
  settle();
  if (wasRunning)
    pressable(button(scr, LV_SYMBOL_STOP "  Stop", 8, BOTTOM - 42, 304, 42, SIGNAL, PAPER), [](lv_event_t*) { scriptStop(); });
  else
    pressable(button(scr, "Done", 8, BOTTOM - 42, 304, 42, pal->raised, pal->text),
              [](lv_event_t*) { leaveOutput(), rebuildPage(); });
}

void build(lv_obj_t* scr) {
  out = sheet = nullptr;
  if (view == RUNNING) output(scr);
  else if (view == EDIT) editor(scr);
  else if (view == ADD) adder(scr);
  else if (view == MORE) more(scr);
  else scripts(scr);
}

void tick(uint32_t) {
  if (view == EDIT && sheet && reveal) {
    reveal = false;
    int y = lv_obj_get_scroll_y(sheet);
    if (chosen * ROW < y) y = chosen * ROW;
    else if ((chosen + 1) * ROW > y + TALL) y = (chosen + 1) * ROW - TALL;
    lv_obj_update_layout(sheet);
    lv_obj_scroll_to_y(sheet, y, LV_ANIM_OFF);
    scrolledTo = y;
    place();
  }
  if (view != RUNNING) return;
  if (scriptRunning() != wasRunning) return rebuildPage();
  if (wasRunning) stayAwake();
  String now = scriptLog();
  if (out && now != shown) {
    lv_label_set_text(out, (shown = now).c_str());
    settle();
  }
}

void action() {  // the right circle: run what is being edited, or stop what is running
  if (view == EDIT && !lines.empty()) run(EDIT);
  else if (view == RUNNING && scriptRunning()) scriptStop();
}

bool back() {
  if (view == BROWSE) return false;
  if (view == RUNNING) leaveOutput();
  else if (view == EDIT) browse();
  else view = EDIT, reveal = true;
  return true;
}

void enter() {
  browse();
  if (scriptRunning() && !scriptIsApp() && !scriptInBackground()) watch();
  after = BROWSE;
}

}  // namespace

const App scriptsApp = {heading, build, tick, action, back, enter, false};

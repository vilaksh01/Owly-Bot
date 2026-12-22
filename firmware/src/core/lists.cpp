// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/lists.h"

#include <Preferences.h>
#include <SD.h>
#include <time.h>

#include "core/settings.h"
#include "core/state.h"
#include "core/store.h"

namespace {

struct Todo {
  char text[TODO_TEXT];
  uint32_t due;  // local seconds since 1970; 0 = no reminder
  uint8_t done, rang;
};

Todo todos[MAX_TODOS];
int todos_ = 0;
uint32_t version = 1, id = 0;
Spend spends[MAX_SPENDS];
int spends_ = 0;

const char* const CATEGORIES[] = {"Food", "Travel", "Shop", "Bills", "Other"};
const int CATEGORY_COUNT = sizeof(CATEGORIES) / sizeof(*CATEGORIES);
const char* const SIGNS[] = {"\xE2\x82\xB9", "$", "\xE2\x82\xAC", "\xC2\xA3", "\xC2\xA5"};  // rupee, dollar, euro, pound, yen
const int SIGN_COUNT = sizeof(SIGNS) / sizeof(*SIGNS);

void keep(const char* key, const void* data, size_t bytes) {
  Preferences p;
  p.begin("owlylists", false);
  if (bytes) p.putBytes(key, data, bytes);
  else p.remove(key);
  p.end();
}

void saveTodos() {
  keep("todo", todos, todos_ * sizeof(Todo));
  version++;
}
void saveSpends() { keep("spend", spends, spends_ * sizeof(Spend)); }

// One line in the card's file. A removal is written as a negative amount, so the file adds up.
void record(const Spend& s, bool removed) {
  if (!storeReady()) return;
  bool fresh = !SD.exists("/owly/expenses.csv");
  File f = SD.open("/owly/expenses.csv", FILE_APPEND);
  if (!f) return;
  if (fresh) f.println("date,time,amount,category,note");
  time_t at = s.at;
  struct tm t;
  localtime_r(&at, &t);
  char when[24];
  strftime(when, sizeof(when), "%Y-%m-%d,%H:%M", &t);
  f.printf("%s,%s%lu.%02lu,%s,%s\n", when, removed ? "-" : "", (unsigned long)(s.cents / 100),
           (unsigned long)(s.cents % 100), CATEGORIES[s.category % CATEGORY_COUNT], removed ? "removed" : "");
  f.close();
}

bool sameDay(const struct tm& a, const struct tm& b) { return a.tm_year == b.tm_year && a.tm_yday == b.tm_yday; }

// Adds up the entries of today or of this month, one category or all (-1).
uint64_t total(bool dayOnly, int category) {
  time_t wall = time(nullptr);
  struct tm now;
  localtime_r(&wall, &now);
  uint64_t sum = 0;
  for (int i = 0; i < spends_; i++) {
    time_t at = spends[i].at;
    struct tm t;
    localtime_r(&at, &t);
    bool inside = dayOnly ? sameDay(t, now) : t.tm_year == now.tm_year && t.tm_mon == now.tm_mon;
    if (inside && (category < 0 || spends[i].category == category)) sum += spends[i].cents;
  }
  return sum;
}

template <typename T>
int load(Preferences& p, const char* key, T* into, int most) {
  size_t bytes = p.isKey(key) ? p.getBytesLength(key) : 0;
  if (!bytes || bytes > most * sizeof(T) || bytes % sizeof(T)) return 0;
  p.getBytes(key, into, bytes);
  return bytes / sizeof(T);
}

}  // namespace

void listsBegin() {
  Preferences p;
  p.begin("owlylists", true);
  todos_ = load(p, "todo", todos, MAX_TODOS);
  spends_ = load(p, "spend", spends, MAX_SPENDS);
  p.end();
  for (int i = 0; i < todos_; i++) todos[i].text[TODO_TEXT - 1] = 0;
  p.begin("owlylists", false);
  id = p.getUInt("id", 0);
  if (!id) p.putUInt("id", id = esp_random() | 1);
  p.end();
}

uint32_t listsId() { return id; }

int todoCount() { return todos_; }
int todoOpen() {
  int n = 0;
  for (int i = 0; i < todos_; i++) n += !todos[i].done;
  return n;
}
const char* todoText(int i) { return i >= 0 && i < todos_ ? todos[i].text : ""; }
bool todoDone(int i) { return i >= 0 && i < todos_ && todos[i].done; }
uint32_t todoVersion() { return version; }

// Copies a task's text into place, without leaving half a character at the cut.
static bool setText(char* into, const String& text) {
  String t = text;
  t.replace("\n", " ");
  t.trim();
  if (!t.length()) return false;
  strlcpy(into, t.c_str(), TODO_TEXT);
  size_t n = strlen(into), lead = n;
  while (lead && (into[lead - 1] & 0xC0) == 0x80) lead--;
  if (lead && (uint8_t)into[lead - 1] >= 0xC0) {
    uint8_t first = into[lead - 1];
    size_t needs = first >= 0xF0 ? 4 : first >= 0xE0 ? 3 : 2;
    if (n - (lead - 1) < needs) into[lead - 1] = 0;
  }
  return true;
}

bool todoAdd(const String& text, bool done, uint32_t due) {
  if (todos_ >= MAX_TODOS) return false;
  Todo& t = todos[todos_];
  if (!setText(t.text, text)) return false;
  t.done = done;
  t.due = due;
  t.rang = due && due <= (uint32_t)time(nullptr);  // already past when it arrived: listed, not rung
  todos_++;
  saveTodos();
  return true;
}

uint32_t todoDue(int i) { return i >= 0 && i < todos_ ? todos[i].due : 0; }

void todoSetDue(int i, uint32_t due) {
  if (i < 0 || i >= todos_) return;
  todos[i].due = due;
  todos[i].rang = 0;
  saveTodos();
}

void todoRename(int i, const String& text) {
  if (i >= 0 && i < todos_ && setText(todos[i].text, text)) saveTodos();
}

int todoFind(const String& text) {
  for (int i = 0; i < todos_; i++)
    if (!todos[i].done && text == todos[i].text) return i;
  return -1;
}

int todoReminderDue(uint32_t now) {
  for (int i = 0; i < todos_; i++)
    if (todos[i].due && !todos[i].done && !todos[i].rang && todos[i].due <= now) return i;
  return -1;
}

void todoRang(int i) {
  if (i < 0 || i >= todos_) return;
  todos[i].rang = 1;
  keep("todo", todos, todos_ * sizeof(Todo));  // not a change worth syncing
}

uint32_t todoNextReminder(uint32_t now) {
  uint32_t best = 0;
  for (int i = 0; i < todos_; i++)
    if (todos[i].due > now && !todos[i].done && (!best || todos[i].due < best)) best = todos[i].due;
  return best;
}

void todoClear() {
  todos_ = 0;
  saveTodos();
}

void todoToggle(int i) {
  if (i < 0 || i >= todos_) return;
  todos[i].done = !todos[i].done;
  saveTodos();
}

void todoRemove(int i) {
  if (i < 0 || i >= todos_) return;
  for (int k = i; k < todos_ - 1; k++) todos[k] = todos[k + 1];
  todos_--;
  saveTodos();
}

void todoClearDone() {
  int kept = 0;
  for (int i = 0; i < todos_; i++)
    if (!todos[i].done) todos[kept++] = todos[i];
  todos_ = kept;
  saveTodos();
}

int spendCount() { return spends_; }
Spend spendAt(int i) { return i >= 0 && i < spends_ ? spends[i] : Spend(); }

void spendAdd(uint32_t cents, uint8_t category) {
  if (!cents) return;
  if (spends_ == MAX_SPENDS) {
    for (int i = 0; i < MAX_SPENDS - 1; i++) spends[i] = spends[i + 1];
    spends_--;
  }
  Spend& s = spends[spends_++];
  s.at = time(nullptr);
  s.cents = cents;
  s.category = category % CATEGORY_COUNT;
  saveSpends();
  record(s, false);
}

void spendRemove(int i) {
  if (i < 0 || i >= spends_) return;
  record(spends[i], true);
  for (int k = i; k < spends_ - 1; k++) spends[k] = spends[k + 1];
  spends_--;
  saveSpends();
}

uint64_t spentToday() { return total(true, -1); }
uint64_t spentThisMonth() { return total(false, -1); }
uint64_t spentThisMonth(uint8_t category) { return total(false, category); }
int categoryCount() { return CATEGORY_COUNT; }
const char* categoryName(int i) { return CATEGORIES[i >= 0 && i < CATEGORY_COUNT ? i : CATEGORY_COUNT - 1]; }

// Until you choose, rupees in India's time zone and dollars elsewhere.
static int sign() {
  if (cfg.currency) return (cfg.currency - 1) % SIGN_COUNT;
  time_t now = time(nullptr);
  struct tm t, u;
  localtime_r(&now, &t);
  gmtime_r(&now, &u);
  Preferences p;
  p.begin("owlynet", true);
  String minutes = p.isKey("tz") ? p.getString("tz") : String("");
  p.end();
  return minutes == "330" ? 0 : 1;
}

const char* currencySign() { return SIGNS[sign()]; }

void currencyNext() {
  cfg.currency = (sign() + 1) % SIGN_COUNT + 1;
  settingsSave();
}

String money(uint64_t cents) {
  String whole((unsigned long)(cents / 100));
  for (int at = (int)whole.length() - 3; at > 0; at -= 3) whole = whole.substring(0, at) + "," + whole.substring(at);
  if (cents % 100) {
    char part[4];
    snprintf(part, sizeof(part), ".%02u", (unsigned)(cents % 100));
    whole += part;
  }
  return whole;
}

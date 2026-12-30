// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Expenses: an amount, a category, done. Kept in flash and, with a card, in /owly/expenses.csv.
#include <time.h>

#include "apps/apps.h"
#include "core/text/clock_text.h"
#include "core/data/lists.h"
#include "core/state.h"
#include "ui/fonts.h"
#include "ui/ui_kit.h"
#include "core/lang.h"
#include "core/settings.h"

namespace {

enum View : uint8_t { LIST, AMOUNT, CATEGORY, ITEM };
View view = LIST;
String typed;  // the amount as keyed in
int at = -1;   // the entry on the ITEM view
lv_obj_t* figure = nullptr;

const int RECENT = 30;  // rows on screen; the card's file keeps them all

void show(View v) {
  view = v;
  rebuildPage();
}

String amount(uint64_t cents) { return String(currencySign()) + money(cents); }

uint32_t cents() {
  int dot = typed.indexOf('.');
  uint32_t whole = (dot < 0 ? typed : typed.substring(0, dot)).toInt();
  String part = dot < 0 ? String("") : typed.substring(dot + 1);
  while (part.length() < 2) part += '0';
  return whole * 100 + part.toInt();
}

// "Today 6:40 PM", "Yesterday 9:00 AM", "12 Dec".
String whenWords(uint32_t stamp) {
  time_t then = stamp, now = time(nullptr), before = now - 86400;
  struct tm t, today, yesterday;
  localtime_r(&then, &t);
  localtime_r(&now, &today);
  localtime_r(&before, &yesterday);
  auto same = [&](const struct tm& d) { return d.tm_year == t.tm_year && d.tm_yday == t.tm_yday; };
  if (same(today)) return T("Today") + " " + timeOfDay(t.tm_hour, t.tm_min);
  if (same(yesterday)) return T("Yesterday") + " " + timeOfDay(t.tm_hour, t.tm_min);
  char date[12];
  dateText(date, sizeof(date), DATE_SHORT, t.tm_wday, t.tm_mday, t.tm_mon, cfg.lang);
  return date;
}

void add() {
  if (!st.clockSet) return (void)toast("Clock not set", "Set date and time", SIGNAL);
  typed = "";
  show(AMOUNT);
}

void rightAligned(lv_obj_t* row, const String& text, const lv_font_t* font, uint32_t colour) {
  lv_obj_align(label(row, text, font, colour, 0, 0), LV_ALIGN_RIGHT_MID, -14, 0);
}

void entries(lv_obj_t* scr) {
  lv_obj_t* list = makeList(scr);
  lv_obj_t* totals = card(list, 60);
  label(totals, "Today", &owlyFont12, pal->dim, 14, 9);
  label(totals, amount(spentToday()), &owlyFont20, pal->text, 14, 29, 130);
  label(totals, "This month", &owlyFont12, pal->dim, 158, 9);
  label(totals, amount(spentThisMonth()), &owlyFont20, pal->text, 158, 29, 138);

  lv_obj_t* fresh = card(list, 44);
  lv_obj_center(label(fresh, LV_SYMBOL_PLUS "  Add expense", &owlyFont16, SIGNAL, 0, 0));
  pressable(fresh, [](lv_event_t*) { add(); });

  for (int i = spendCount() - 1; i >= 0 && i >= spendCount() - RECENT; i--) {
    Spend s = spendAt(i);
    lv_obj_t* row = card(list, 52);
    label(row, categoryName(s.category), &owlyFont16, pal->text, 14, 9, 140);
    label(row, whenWords(s.at), &owlyFont12, pal->dim, 14, 31, 160);
    rightAligned(row, amount(s.cents), &owlyFont16, pal->text);
    pressable(row, [](lv_event_t* e) {
      at = (int)(intptr_t)lv_event_get_user_data(e);
      show(ITEM);
    }, i);
  }

  if (spentThisMonth()) section(list, "THIS MONTH");
  for (int c = 0; c < categoryCount(); c++)
    if (uint64_t sum = spentThisMonth((uint8_t)c)) infoRow(list, categoryName(c), amount(sum));

  lv_obj_t* currency = card(list, 44);
  label(currency, "Currency", &owlyFont16, pal->text, 14, 13);
  rightAligned(currency, currencySign(), &owlyFont16, SIGNAL);
  pressable(currency, [](lv_event_t*) {
    currencyNext();
    rebuildPage();
  });
}

void showFigure() { lv_label_set_text(figure, (String(currencySign()) + (typed.length() ? typed : String("0"))).c_str()); }

void onKey(lv_event_t* e) {
  static const char* const VALUES = "123456789.0<";
  char key = VALUES[(intptr_t)lv_event_get_user_data(e)];
  int dot = typed.indexOf('.');
  if (key == '<') {
    if (typed.length()) typed.remove(typed.length() - 1);
  } else if (key == '.') {
    if (dot < 0) typed += typed.length() ? "." : "0.";
  } else if (dot < 0 ? typed.length() < 7 : (int)typed.length() - dot <= 2) {
    if (typed == "0") typed = "";
    typed += key;
  }
  showFigure();
}

void keypad(lv_obj_t* scr) {
  figure = label(scr, "", &owlyFont20, pal->text, 0, 0);
  lv_obj_align(figure, LV_ALIGN_TOP_MID, 0, 38);
  showFigure();
  static const char* const FACES[] = {"1", "2", "3", "4", "5", "6", "7", "8", "9", ".", "0", LV_SYMBOL_BACKSPACE};
  const int wide = 73, tall = 37, top = 68, step = wide + 4;
  for (int i = 0; i < 12; i++)
    pressable(button(scr, FACES[i], MARGIN + (i % 3) * step, top + (i / 3) * (tall + 4), wide, tall, pal->card, pal->text),
              onKey, i);
  pressable(button(scr, "Next", MARGIN + 3 * step, top, wide, 4 * tall + 3 * 4, SIGNAL, PAPER), [](lv_event_t*) {
    if (!cents()) return (void)toast("Enter an amount", "", SIGNAL);
    show(CATEGORY);
  });
}

void categories(lv_obj_t* scr) {
  lv_obj_align(label(scr, amount(cents()), &owlyFont20, pal->text, 0, 0), LV_ALIGN_TOP_MID, 0, 38);
  for (int i = 0; i < categoryCount(); i++)
    pressable(button(scr, categoryName(i), MARGIN + (i % 2) * 156, 70 + (i / 2) * 52, 148, 46, pal->card, pal->text),
              [](lv_event_t* e) {
                spendAdd(cents(), (uint8_t)(intptr_t)lv_event_get_user_data(e));
                show(LIST);
              }, i);
}

void entry(lv_obj_t* scr) {
  Spend s = spendAt(at);
  lv_obj_t* sheet = box(scr, MARGIN, 36, 320 - 2 * MARGIN, 120, pal->card, 14);
  lv_obj_align(label(sheet, categoryName(s.category), &owlyFont16, pal->dim, 0, 0), LV_ALIGN_TOP_MID, 0, 18);
  lv_obj_align(label(sheet, amount(s.cents), &owlyFont20, pal->text, 0, 0), LV_ALIGN_CENTER, 0, 0);
  lv_obj_align(label(sheet, whenWords(s.at), &owlyFont14, pal->dim, 0, 0), LV_ALIGN_BOTTOM_MID, 0, -18);
  confirmButton(scr, "Delete", "Tap again", MARGIN, BOTTOM - KEY_H, 320 - 2 * MARGIN, KEY_H, [](lv_event_t*) {
    spendRemove(at);
    show(LIST);
  });
}

void build(lv_obj_t* scr) {
  if (view == ITEM && (at < 0 || at >= spendCount())) view = LIST;
  if (view == AMOUNT) keypad(scr);
  else if (view == CATEGORY) categories(scr);
  else if (view == ITEM) entry(scr);
  else entries(scr);
}

bool back() {
  if (view == LIST) return false;
  view = view == CATEGORY ? AMOUNT : LIST;
  return true;
}

void enter() { view = LIST; }

}  // namespace

const App spendApp = {"Expenses", build, nullptr, add, back, enter, false};

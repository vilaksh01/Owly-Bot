// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The things you keep: tasks and spending. Both live in flash, so they work without a card;
// spending is also written to /owly/expenses.csv for your spreadsheet.
#pragma once
#include <Arduino.h>

const int MAX_TODOS = 30, TODO_TEXT = 64;
const int MAX_SPENDS = 150;  // the newest; the card's file keeps them all

struct Spend {
  uint32_t at = 0;     // local time, seconds since 1970
  uint32_t cents = 0;  // hundredths of the currency
  uint8_t category = 0;
};

void listsBegin();

// ---- to do ----
int todoCount();
int todoOpen();  // not yet done
const char* todoText(int i);
bool todoDone(int i);
bool todoAdd(const String& text, bool done = false, uint32_t due = 0);  // false when full or empty
uint32_t todoDue(int i);                  // local seconds since 1970; 0 = no reminder
void todoSetDue(int i, uint32_t due);
void todoRename(int i, const String& text);
int todoFind(const String& text);         // an unfinished one with exactly this text, or -1
int todoReminderDue(uint32_t now);        // one whose time has come and has not rung, or -1
void todoRang(int i);
uint32_t todoNextReminder(uint32_t now);  // the soonest still to come, or 0
void todoClear();
uint32_t listsId();  // changes if the lists were ever wiped, so a sync does not delete the other side
void todoToggle(int i);
void todoRemove(int i);
void todoClearDone();
uint32_t todoVersion();  // changes whenever the list does

// ---- spending ----
int spendCount();
Spend spendAt(int i);  // oldest first
void spendAdd(uint32_t cents, uint8_t category);
void spendRemove(int i);
uint64_t spentToday();
uint64_t spentThisMonth();
uint64_t spentThisMonth(uint8_t category);
int categoryCount();
const char* categoryName(int i);
const char* currencySign();
void currencyNext();
String money(uint64_t cents);  // "1,250" or "1,250.50"

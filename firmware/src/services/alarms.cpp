// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "services/alarms.h"

#include <M5Unified.h>
#include <Preferences.h>
#include <time.h>

#include "core/lists.h"
#include "hal/fx.h"
#include "core/state.h"
#include "ui/ui_kit.h"
#include "core/lang.h"
#include "core/settings.h"

namespace {

const uint32_t SNOOZE_MS = 9 * 60000, RING_MS = 90000;
const int MAX_UNANSWERED = 3;  // it snoozes itself this often before giving up

Alarm alarms[MAX_ALARMS];
int count = 0;
Countdown timers[MAX_TIMERS];
Stopwatch watch;

enum Kind : uint8_t { ALARM, TIMER, REMINDER };
bool isRinging = false;
Kind kind = ALARM;
String title, snoozed;  // what is ringing; which alarm is waiting to ring again
uint32_t ringSince = 0, snoozeAt = 0;
int unanswered = 0;
time_t checkedMinute = 0;

void save() {
  Preferences p;
  p.begin("owlyclock", false);
  if (count) p.putBytes("alarms", alarms, count * sizeof(Alarm));
  else p.remove("alarms");
  p.end();
}


void ring(const String& what, Kind as) {
  title = what;
  kind = as;
  isRinging = true;
  ringSince = millis();
  fxAlarm(true);
}

void quiet() {
  isRinging = false;
  fxAlarm(false);
}

// Minutes from now until it next rings; a week or more means never.
int minutesUntil(const Alarm& a, const struct tm& now) {
  if (!a.on) return 8 * 24 * 60;
  int today = now.tm_hour * 60 + now.tm_min, at = a.hour * 60 + a.minute;
  for (int ahead = 0; ahead <= 7; ahead++) {
    if (ahead == 0 && at <= today) continue;
    if (a.days && !(a.days >> ((now.tm_wday + ahead) % 7) & 1)) continue;
    return ahead * 24 * 60 + at - today;
  }
  return 8 * 24 * 60;
}

bool matches(const Alarm& a, const struct tm& t) {
  return a.on && a.hour == t.tm_hour && a.minute == t.tm_min && (!a.days || a.days >> t.tm_wday & 1);
}

}  // namespace

void alarmsBegin() {
  Preferences p;
  p.begin("owlyclock", true);
  size_t bytes = p.isKey("alarms") ? p.getBytesLength("alarms") : 0;
  if (bytes && bytes <= sizeof(alarms) && bytes % sizeof(Alarm) == 0) {
    p.getBytes("alarms", alarms, bytes);
    count = bytes / sizeof(Alarm);
  }
  p.end();
  M5.Rtc.disableIRQ();  // the alarm that may have switched us on has done its job
  M5.Rtc.clearIRQ();
}

void alarmsPoll() {
  uint32_t now = millis();
  for (int i = 0; i < MAX_TIMERS; i++) {
    Countdown& t = timers[i];
    if (!t.used || !t.running || now - t.since < t.left) continue;
    uint32_t minutes = (t.total + 30000) / 60000;
    t.used = false;
    unanswered = 0;
    ring(minutes ? String(minutes) + " minute timer" : String("Timer"), TIMER);
  }
  if (st.clockSet) {
    time_t wall = time(nullptr);
    if (wall / 60 != checkedMinute) {
      checkedMinute = wall / 60;
      struct tm t;
      localtime_r(&wall, &t);
      for (int i = 0; i < count; i++) {
        if (!matches(alarms[i], t)) continue;
        if (!alarms[i].days) {  // a one-off is spent
          alarms[i].on = false;
          save();
        }
        unanswered = 0;
        snoozeAt = 0;
        snoozed = timeOfDay(alarms[i].hour, alarms[i].minute);
        ring(snoozed, ALARM);
      }
    }
  }
  if (snoozeAt && (int32_t)(now - snoozeAt) >= 0) {
    snoozeAt = 0;
    ring(snoozed, ALARM);
  }
  if (!isRinging && st.clockSet) {  // a task's reminder waits for anything already ringing
    uint32_t wall = time(nullptr);
    int i = todoReminderDue(wall);
    if (i >= 0) {
      bool stale = wall - todoDue(i) > 12 * 3600;  // Owly was off: say so without making a noise
      todoRang(i);
      if (stale) toast("Missed reminder", todoText(i), SIGNAL);
      else ring(todoText(i), REMINDER);
    }
  }
  // millis() again: ring() above stamps a later moment than `now`, and `now - ringSince` would wrap
  if (isRinging && millis() - ringSince > RING_MS) {  // nobody came
    quiet();
    if (kind == ALARM && ++unanswered < MAX_UNANSWERED) snoozeAt = (now + SNOOZE_MS) | 1;
    else toast(kind == TIMER ? "Timer ended" : kind == REMINDER ? "Reminder" : "Missed alarm", title, SIGNAL);
  }
}

int alarmCount() { return count; }
Alarm alarmAt(int i) { return i >= 0 && i < count ? alarms[i] : Alarm(); }

void alarmSet(int i, const Alarm& a) {
  if (i < 0 || i >= count) return;
  alarms[i] = a;
  save();
}

int alarmAdd(const Alarm& a) {
  if (count >= MAX_ALARMS) return -1;
  alarms[count] = a;
  count++;
  save();
  return count - 1;
}

void alarmRemove(int i) {
  if (i < 0 || i >= count) return;
  for (int k = i; k < count - 1; k++) alarms[k] = alarms[k + 1];
  count--;
  save();
}

String alarmRepeat(uint8_t days) {
  if (!days) return tr("Once", cfg.lang);
  if (days == 0x7F) return tr("Every day", cfg.lang);
  if (days == 0x3E) return tr("Weekdays", cfg.lang);
  if (days == 0x41) return tr("Weekends", cfg.lang);
    String out;
  for (int i = 0; i < 7; i++)
    if (days >> i & 1) {
      char name[16];
      dateText(name, sizeof name, DATE_WEEKDAY, i, 1, 0, cfg.lang);
      out += (out.length() ? " " : "") + String(name);
    }
  return out;
}

String alarmNext() {
  if (!st.clockSet) return "";
  time_t wall = time(nullptr);
  struct tm t;
  localtime_r(&wall, &t);
  int best = 8 * 24 * 60, at = -1;
  for (int i = 0; i < count; i++) {
    int in = minutesUntil(alarms[i], t);
    if (in < best) best = in, at = i;
  }
  return at < 0 ? String("") : timeOfDay(alarms[at].hour, alarms[at].minute);
}

void alarmsArmWake() {
  if (!st.clockSet) return;
  time_t wall = time(nullptr);
  struct tm t;
  localtime_r(&wall, &t);
  int best = 8 * 24 * 60;
  for (int i = 0; i < count; i++) best = min(best, minutesUntil(alarms[i], t));
  if (uint32_t next = todoNextReminder(wall)) best = min<int>(best, (next - (wall - t.tm_sec)) / 60);
  if (best >= 8 * 24 * 60) return;
  time_t due = wall - t.tm_sec + best * 60;
  struct tm d;
  localtime_r(&due, &d);
  m5::rtc_date_t date(d.tm_year + 1900, d.tm_mon + 1, d.tm_mday, d.tm_wday);
  m5::rtc_time_t time_(d.tm_hour, d.tm_min, 0);
  M5.Rtc.setAlarmIRQ(date, time_);
}

bool alarmsDue() {
  if (!st.clockSet) return false;
  time_t wall = time(nullptr);
  struct tm t;
  localtime_r(&wall, &t);
  for (int i = 0; i < count; i++)
    if (matches(alarms[i], t)) return true;
  return todoReminderDue(wall) >= 0;
}

// ---------------------------------------------------------------- timers
bool timerStart(uint32_t seconds) {
  for (Countdown& t : timers) {
    if (t.used) continue;
    t.used = t.running = true;
    t.total = t.left = seconds * 1000;
    t.since = millis();
    return true;
  }
  return false;
}

Countdown timerAt(int i) { return i >= 0 && i < MAX_TIMERS ? timers[i] : Countdown(); }

uint32_t timerLeft(int i) {
  Countdown t = timerAt(i);
  if (!t.running) return t.left;
  uint32_t gone = millis() - t.since;
  return gone >= t.left ? 0 : t.left - gone;
}

void timerToggle(int i) {
  if (i < 0 || i >= MAX_TIMERS || !timers[i].used) return;
  timers[i].left = timerLeft(i);
  timers[i].running = !timers[i].running;
  timers[i].since = millis();
}

void timerAdd(int i, uint32_t seconds) {
  if (i < 0 || i >= MAX_TIMERS || !timers[i].used) return;
  timers[i].left += seconds * 1000;
  timers[i].total += seconds * 1000;
}

void timerRemove(int i) {
  if (i >= 0 && i < MAX_TIMERS) timers[i].used = false;
}

int timersActive() {
  int n = 0;
  for (const Countdown& t : timers) n += t.used;
  return n;
}

// ---------------------------------------------------------------- stopwatch
const Stopwatch& stopwatch() { return watch; }
uint32_t stopwatchTime() { return watch.kept + (watch.running ? millis() - watch.since : 0); }

void stopwatchToggle() {
  if (watch.running) watch.kept = stopwatchTime();
  else watch.since = millis();
  watch.running = !watch.running;
}

void stopwatchLapOrReset() {
  if (!watch.running) {
    watch.kept = 0;
    watch.lapCount = 0;
    return;
  }
  if (watch.lapCount == MAX_LAPS) {  // the oldest makes room
    for (int i = 0; i < MAX_LAPS - 1; i++) watch.laps[i] = watch.laps[i + 1];
    watch.lapCount--;
  }
  watch.laps[watch.lapCount++] = stopwatchTime();
}

// ---------------------------------------------------------------- ringing
bool ringing() { return isRinging; }
bool ringingIsTimer() { return kind == TIMER; }
bool ringingIsReminder() { return kind == REMINDER; }
String ringTitle() { return title; }

void ringStop() {
  quiet();
  if (kind == ALARM) snoozeAt = 0;
}

void ringDone() {
  quiet();
  int i = todoFind(title);
  if (i >= 0) todoToggle(i);
}

void ringLater() {
  quiet();
  int i = kind == REMINDER ? todoFind(title) : -1;
  if (kind == TIMER) timerStart(60);
  else if (i >= 0) todoSetDue(i, time(nullptr) + 600);
  else if (kind == ALARM) snoozeAt = (millis() + SNOOZE_MS) | 1;
}

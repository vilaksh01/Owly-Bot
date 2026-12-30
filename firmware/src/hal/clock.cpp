// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/clock.h"

#include <M5Unified.h>
#include <sys/time.h>

#include "core/state.h"

bool clockRead(struct tm& now) {
  auto d = M5.Rtc.getDateTime();
  now = {};
  now.tm_year = d.date.year - 1900, now.tm_mon = d.date.month - 1, now.tm_mday = d.date.date;
  now.tm_hour = d.time.hours, now.tm_min = d.time.minutes, now.tm_sec = d.time.seconds;
  return d.date.year >= 2025;
}

void clockSet(const struct tm& now) { M5.Rtc.setDateTime(&now); }

void clockWakeAt(const struct tm& at) {
  m5::rtc_date_t date(at.tm_year + 1900, at.tm_mon + 1, at.tm_mday, at.tm_wday);
  m5::rtc_time_t time(at.tm_hour, at.tm_min, 0);
  M5.Rtc.setAlarmIRQ(date, time);
}

void clockWakeClear() {
  M5.Rtc.disableIRQ();
  M5.Rtc.clearIRQ();
}

void setClockEpoch(uint32_t localEpoch) {
  struct timeval tv = {(time_t)localEpoch, 0};
  settimeofday(&tv, nullptr);
  st.clockSet = true;
  struct tm t;
  time_t s = localEpoch;
  gmtime_r(&s, &t);
  clockSet(t);  // survives a restart
  st.dirty = true;
}

void setClock(int year, int month, int day, int hour, int minute, int second) {
  struct tm t = {};
  t.tm_year = year - 1900;
  t.tm_mon = month - 1;
  t.tm_mday = day;
  t.tm_hour = hour;
  t.tm_min = minute;
  t.tm_sec = second;
  setClockEpoch(mktime(&t));  // TZ is unset, so this treats the fields as they are
}

void clockStart() {
  struct tm t;
  if (clockRead(t)) setClock(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec);
}

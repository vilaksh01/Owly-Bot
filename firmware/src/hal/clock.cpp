// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "hal/clock.h"

#include <M5Unified.h>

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

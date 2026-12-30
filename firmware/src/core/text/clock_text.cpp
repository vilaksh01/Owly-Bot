// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#include "core/text/clock_text.h"

#include <time.h>

#include "core/settings.h"
#include "core/state.h"

const char* amPm(int hour) { return !cfg.hour12 ? "" : hour < 12 ? "AM" : "PM"; }

String timeDigits(int hour, int minute) {
  char s[8];
  if (cfg.hour12) snprintf(s, sizeof(s), "%d:%02d", hour % 12 ? hour % 12 : 12, minute);
  else snprintf(s, sizeof(s), "%02d:%02d", hour, minute);
  return s;
}

String timeOfDay(int hour, int minute) {
  String s = timeDigits(hour, minute);
  return cfg.hour12 ? s + " " + amPm(hour) : s;
}

String timeNow() {
  if (!st.clockSet) return "";
  time_t now = time(nullptr);
  struct tm t;
  localtime_r(&now, &t);
  return timeOfDay(t.tm_hour, t.tm_min);
}

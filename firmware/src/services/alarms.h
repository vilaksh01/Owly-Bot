// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Alarms, countdown timers and the stopwatch. They keep time on any screen and with the
// screen off; alarms are kept across restarts, and the clock chip is asked to switch Owly
// on for the next one if it has been powered off.
#pragma once
#include <Arduino.h>

const int MAX_ALARMS = 8, MAX_TIMERS = 4, MAX_LAPS = 20;

struct Alarm {
  uint8_t hour = 7, minute = 0;
  uint8_t days = 0;  // bit 0 = Sunday; 0 = once
  bool on = true;
};

struct Countdown {
  bool used = false, running = false;
  uint32_t total = 0, left = 0;  // ms
  uint32_t since = 0;            // millis() when it last started running
};

struct Stopwatch {
  bool running = false;
  uint32_t kept = 0, since = 0;
  uint32_t laps[MAX_LAPS] = {};  // total time at each, newest last
  int lapCount = 0;
};

void alarmsBegin();
void alarmsPoll();  // call from loop()

// ---- alarms ----
int alarmCount();
Alarm alarmAt(int i);
void alarmSet(int i, const Alarm& a);
int alarmAdd(const Alarm& a);  // its place, or -1 when full
void alarmRemove(int i);
String alarmRepeat(uint8_t days);  // "Once", "Every day"...
String alarmNext();                // "07:00", the soonest one that is on, or ""
void alarmsArmWake();              // before powering off
bool alarmsDue();                  // one is due this very minute

// ---- timers ----
bool timerStart(uint32_t seconds);  // false when four are already going
Countdown timerAt(int i);
void timerToggle(int i);
void timerAdd(int i, uint32_t seconds);
void timerRemove(int i);
uint32_t timerLeft(int i);
int timersActive();

// ---- stopwatch ----
const Stopwatch& stopwatch();
uint32_t stopwatchTime();
void stopwatchToggle();
void stopwatchLapOrReset();  // a lap while running, clear when stopped

// ---- ringing ----
bool ringing();
bool ringingIsTimer();
bool ringingIsReminder();  // a task from the to-do list
String ringTitle();
void ringStop();
void ringDone();  // a reminder: tick the task off
void ringLater();  // an alarm: nine minutes. A timer: one more. A reminder: ten.

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The time in words, on the 12 or 24 hour clock of the settings.
#pragma once
#include <Arduino.h>

String timeOfDay(int hour, int minute);   // "9:41 PM" or "21:41"
String timeDigits(int hour, int minute);  // "9:41" or "21:41"
const char* amPm(int hour);               // "AM", "PM", or "" on the 24-hour clock
String timeNow();                         // "14:05", or "" before the clock is set

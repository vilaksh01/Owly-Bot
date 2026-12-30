// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The battery, the cable and switching off.
#pragma once
#include <Arduino.h>

void powerBegin();  // before anything asks for the level
bool powerPoll(bool screenLit);  // call from loop(); true when the cable has just been connected
int batteryPercent();
bool cableIn();
int powerWarning();  // once each: 20 or 10 when the battery falls to it, 0 when it is time to stop
void powerRemember();  // keeps the battery's percentage for the next start
void powerReport(Stream& out);

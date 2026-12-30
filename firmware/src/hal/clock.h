// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The clock chip, which keeps the time while Owly is off and can switch it on. A board without one starts without the time
// until a phone or a computer tells it.
#pragma once
#include <stdint.h>
#include <time.h>

bool clockRead(struct tm& now);         // false: it does not know
void clockSet(const struct tm& now);
void clockWakeAt(const struct tm& at);  // to the minute
void clockWakeClear();

// ---- the time Owly goes by ----
void clockStart();  // from the chip, at the start
// Local wall-clock time, from a phone or a computer. The chip is told too.
void setClock(int year, int month, int day, int hour, int minute, int second);
void setClockEpoch(uint32_t localEpoch);

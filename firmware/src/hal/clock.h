// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The clock chip, which keeps the time while Owly is off and can switch it on. A board without one starts without the time
// until a phone or a computer tells it.
#pragma once
#include <time.h>

bool clockRead(struct tm& now);         // false: it does not know
void clockSet(const struct tm& now);
void clockWakeAt(const struct tm& at);  // to the minute
void clockWakeClear();

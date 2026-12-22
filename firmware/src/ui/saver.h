// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Screensavers. They draw straight to the display and only what changed, which is far faster
// than redrawing a whole screen, so motion stays smooth. While one runs, LVGL is left alone.
#pragma once
#include <Arduino.h>

int saverCount();  // including "Off", which is 0
const char* saverName(int style);

bool saverRunning();
void saverStart(int style);
void saverStop();  // the caller then redraws its own screen
void saverTick(uint32_t now);

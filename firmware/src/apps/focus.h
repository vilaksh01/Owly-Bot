// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Focus sessions: a timer that keeps running on any screen, and a week of history.
#pragma once
#include <Arduino.h>

void focusPoll();  // call from loop()
bool focusRunning();

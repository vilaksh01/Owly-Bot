// SPDX-License-Identifier: Apache-2.0
// Focus sessions: a timer that keeps running on any screen, and a week of history.
#pragma once
#include <Arduino.h>

void focusPoll();  // call from loop()
bool focusRunning();

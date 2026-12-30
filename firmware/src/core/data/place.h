// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Where Owly is and the latest weather there. Owly has no GPS and never guesses: the place comes from
// you (the web page, or `owly.py place` on a computer), and the readings from the web page or the bridge.
#pragma once
#include <Arduino.h>

#include "core/data/weather.h"

void weatherLoad();  // the saved place, at start
const Place& weatherPlace();
const Weather& weatherNow();
uint32_t weatherAgeSeconds();  // since the reading; large when there is none
// False when the place is not real. Kept across restarts.
bool weatherSetPlace(const char* name, float lat, float lon);
void weatherForget();
void weatherHold();  // until a restart, changes stay in memory: demo mode must not write over your place
void weatherSet(const Weather& reading);  // a reading, taken to be from now

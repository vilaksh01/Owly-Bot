// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What the battery saver allows: how bright the screen is and how long it stays on.
#pragma once
#include <Arduino.h>

// Battery saver: 0 = off, 1 = saver, 2 = maximum. "Auto" follows the battery.
int saving();
uint8_t screenBrightness();
uint32_t screenTimeoutMs();

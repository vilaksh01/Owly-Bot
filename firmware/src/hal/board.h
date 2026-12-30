// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What differs from one board to the next. Porting starts here (see docs/PORTING.md).
#pragma once

namespace board {

// The addressable LEDs: M5GO bottom of the Core2 AWS. A board without any sets LED_COUNT to 0.
const int LED_PIN = 25, LED_COUNT = 10;

// The battery's rated size, for estimating the time left.
const int BATTERY_MAH = 500;  // Core2 AWS; the plain Core2 has 390

void begin();  // the chips of the board, before anything else

// Four characters that tell one Owly from another, taken from the chip's address. They end
// the Bluetooth and hotspot names, so two Owlys in one room are never confused.
const char* unitTag();

// The power chip's own temperature in degrees Celsius, or -1 when this board's chip cannot say.
float chipTemperature();

int speed();  // of the processor, in MHz
void setSpeed(int mhz);

// Cuts the power. Returns if the board stays alive anyway, as it does on the USB cable.
void powerOff();

}  // namespace board

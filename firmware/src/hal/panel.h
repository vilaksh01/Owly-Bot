// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// The screen. Pixels are RGB565 in the panel's own byte order, the high byte first.
#pragma once
#include <stdint.h>

#include "hal/canvas.h"

namespace panel {

void light(uint8_t level);  // the backlight, 0 to 255
void sleep();
void wake();
bool inverted();
void invert(bool on);

// The SD card may share the panel's wires: whoever opens the panel closes it again.
void open();
bool isOpen();
void close();

void send(int x, int y, int w, int h, const uint16_t* pixels);  // starts it. The pixels have to stay until wait() returns
void wait();                                                    // for what was sent to arrive
void settle();                                                  // for the panel to be done with everything
void push(int x, int y, int w, int h, const uint16_t* pixels);  // returns when the pixels are no longer needed

void read(int x, int y, int w, int h, uint16_t* pixels);         // what it really shows
void readForComputer(int x, int y, int w, int h, uint16_t* pixels);  // the same, with the low byte first

Surface& surface();  // for drawing on it directly

uint32_t speed();  // how fast pixels are sent, in Hz
void setSpeed(uint32_t hz);

}  // namespace panel

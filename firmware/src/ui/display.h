// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Between the drawing library and the panel: what it has drawn is sent as rows, and only those that changed.
#pragma once
#include <stdint.h>

void displayBegin();
void displayForget();  // something else drew on the panel, so every row is sent next time
void displayNow();     // draws what is waiting, and returns once the panel has it
void displayAside(uint16_t* into);  // draws the screen into this buffer, 320 x 240, and not on the panel
void displayCopy(uint16_t* into);   // draws the screen on the panel and into this buffer, in the computer's byte order
void displaySlide(const uint16_t* picture, int direction);  // slides a screen drawn aside into view
uint16_t* displayBand(int which);  // the library's own two buffers, for drawing between its frames

struct DisplayRows {
  uint32_t drawn, sent;
};
DisplayRows displayRows();    // since it was last asked
DisplayRows displaySecond();  // the same, for the line printed each second
void displaySendAll(bool all);

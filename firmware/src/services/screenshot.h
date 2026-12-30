// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// A picture of the screen, saved on the card where phones keep theirs: Pictures/Screenshots, as
// Screenshot_20261222-143005.png. It is asked for with
// st.shotAt (the control panel's camera, or the web page), and taken once what was in the way has closed.
#pragma once
#include <Arduino.h>

extern const char* const SCREENSHOTS;  // the folder, "/Pictures/Screenshots"
void screenshotPoll();  // call from loop()
// Once the card is ready. copyScreen: writes the 320 x 240 pixels on screen into a buffer.
void screenshotsBegin(void (*copyScreen)(uint16_t* rgb565));
// Takes one now. Returns the file name, or "" and says why in `problem`.
String screenshotNow(String& problem);

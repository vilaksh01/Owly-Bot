// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <Arduino.h>

void uiBegin();
void uiPoll();                 // input, animation, drawing, screen sleep
void uiWake();
void stayAwake();  // call while something is worth watching
void uiShowPowerMenu();
void uiShowCall();             // bring the call screen back
void uiShowKeyboard();
bool uiScreenOn();
void uiShowPage(int page);     // used by the USB test commands
void uiButton(int which, bool held);  // 0 left, 1 middle, 2 right
void uiTouch(int x, int y, int ms = 120);           // a simulated finger tap, for USB testing
void uiDrag(int x1, int y1, int x2, int y2);  // and a swipe
void uiScreenshot(Stream& out);
void uiTexts(Stream& out);  // the words on screen, for tests
void uiAudit(Stream& out);  // names text that is cut off or overlaps
void uiShowCharge();
void uiShowDevices();
void uiShowPanel();
void uiShowSplash();
void uiShowSaver(int style);   // start a screensaver now
void uiBusTest(Stream& out, uint32_t mhz);
void uiBench(Stream& out);

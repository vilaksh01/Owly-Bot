// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
#pragma once
#include <Arduino.h>

void uiBootSplash();  // the start-up animation, before anything slow is begun
void uiBegin();
void uiPoll();                 // input, animation, drawing, screen sleep
void uiWake();
void stayAwake();  // call while something is worth watching
void uiShowPowerMenu();
void uiShowCall();             // bring the call screen back
void uiShowKeyboard();
bool uiScreenOn();
bool uiCovered();  // a call, a question or anything else that wants the screen is over the page
void uiShowPage(int page);     // used by the USB test commands
void uiButton(int which, bool held);  // 0 left, 1 middle, 2 right
void uiTouch(int x, int y, int ms = 120);           // a simulated finger tap, for USB testing
void uiDrag(int x1, int y1, int x2, int y2, int holdMs = 0);  // and a swipe; holdMs first: a long press, then a drag
void uiScreenshot(Stream& out);
void uiCapture(uint16_t* rgb565);  // the screen as it is, 320 x 240, into a buffer you own
void uiTexts(Stream& out);  // the words on screen, for tests
void uiAudit(Stream& out);  // names text that is cut off or overlaps
void uiShowCharge();
void uiShowDevices();
void uiShowPanel();
void uiShowSplash();
void uiShowSaver(int style);   // start a screensaver now
void uiBusTest(Stream& out, uint32_t mhz);
void uiHush();  // takes the banner away
void uiTrace(bool on, bool all);  // print what each update of a page costs
void uiBench(Stream& out);
void uiPanelCheck(Stream& out);
void uiPanelDrawn();  // call after drawing on the panel directly, so the next redraw sends every row

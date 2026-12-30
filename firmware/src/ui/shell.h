// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What the files of the shell share. ui.cpp runs it: which page is shown, the circles, sleep and the loop. Each thing that
// can lie over a page has a file of its own, with a ...Poll() called from uiPoll() and an ...Open() that says it is there.
// Apps use ui/app.h and the rest of the firmware ui/ui.h, not this.
#pragma once
#include <lvgl.h>

#include "ui/app.h"

// ---- ui.cpp ----
const Apps& shellApps();   // what uiBegin() was given
uint32_t uiIdleMs();       // since you last touched anything, or something was worth watching
void screenSleep(bool byButton = false);  // by the side button: one touch does not wake it, so a pocket cannot
void screenLight();        // full brightness at once, without the fade
bool splashOpen();
void pageRoot(Page page);  // straight there, with nothing to go back to but Home
void pageRefresh();        // builds the page on screen again, now
void pageSettle();         // the same, if there is news it does not show yet
const char* pageTitle(int page);
const lv_image_dsc_t* pageBackdrop();  // the wallpaper behind this page, if it has one
uint16_t* pageSideBuffer();  // a whole screen's worth of memory, for drawing off the panel. May be null

// ---- header.cpp ----
void headerBuild(lv_obj_t* screen, const char* title);
void headerBackArea(lv_obj_t* corner);  // the invisible area around the Back arrow
void headerRefresh();
bool headerStale();  // it needs building again, not only refreshing

// ---- keyboard.cpp ----
bool typingOpen();
void typingClose(bool save);
void typingKeys();  // the circles move the cursor and save

// ---- devices.cpp ----
bool devicesOpen();
void devicesClose();
void devicesPoll(bool changed);
bool pairingOpen();
void pairingClose();
void passkeyPoll();
bool passkeyOpen();

// ---- ask_view.cpp, call_view.cpp, ring_view.cpp, update_view.cpp, toast_view.cpp ----
void askPoll();
bool askOpen();
void callPoll();
bool callOpen();
void ringPoll();
bool ringOpen();
void updatePoll();
bool updateOpen();
void toastPoll();
bool toastWaiting();  // one has come that has not been shown

// ---- friends_view.cpp ----
void friendsViewPoll();  // greets an owl that has come near
bool friendsOpen();
void friendsKey(int circle);  // left and middle close it, right waves

// ---- power_view.cpp ----
void powerViewPoll();
void powerButtonPoll();
void chargeShow();
void chargeClose();
bool chargeOpen();
void powerMenuClose();
void powerMenuKeys();
bool powerMenuOpen();

// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// What an app is, and what the shell offers to one. Every screen is an app: the shell (ui.cpp) owns navigation, the
// header, the three circles, overlays and sleep; an app only draws itself and reacts. The apps are in apps/, and
// apps/apps.cpp hands the shell its list, so nothing here knows any of them by more than a page number.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

enum Page : uint8_t { HOME, APPS, INBOX, AGENTS, REMOTE, RECORDER, FILES, PET, PLAY, SETTINGS, CALC, FOCUS, SCRIPTS, WIFI, APPRUN, CLOCKAPP, TODO, NOTES, SPEND, WEATHER, CARDS, TORCHLIGHT, COMPUTER,
                      PAGE_COUNT };

struct App {
  const char* title;
  void (*build)(lv_obj_t* screen);
  void (*tick)(uint32_t now);  // animation and live values; may be null
  void (*action)();            // the right circle; may be null
  bool (*back)();              // true: handled inside the app; may be null
  void (*enter)();             // opened from somewhere else; may be null
  bool live;                   // redraw when phones or agents report something new
  bool (*swipe)(int direction);  // sideways, before the shell reads it as back; may be null
  bool (*paged)();               // swipe() is, right now, a page turn that the finger can drag (see ui/pager.h); null: never
  int pageEnd;                   // the drag moves only what is above this row (a tab bar stays put); 0: the usual
  int pageTop;                   // and only what is below this one; 0: the usual
  // Brings what is on screen up to date by changing only what differs. False: the layout has changed, build it again.
  // Null: always built again.
  bool (*update)();
  bool (*holding)();  // a finger is dragging something in it: the shell reads no swipe from that. May be null
};

// What the shell needs from the apps, given to uiBegin().
struct Apps {
  const App* const* list;                   // PAGE_COUNT of them, in the order of Page
  bool (*settingUp)();                      // the first-start steps lie over the page
  void (*setUpKey)(int circle);             // and take the circles
  bool (*focusing)();                       // a focus session is running
  void (*runCard)(const String& file);      // start an app from the card
  void (*cardPoll)(bool visible);           // keeps such an app going
  void (*showFile)(const String& path);     // open Files on this file
};

void openPage(Page page);
void goBack();
void rebuildPage(int scroll = -1);  // redraw on the next pass, at the same scroll position or at this one
int pageScroll();  // how far the page's list is scrolled
int currentPage();
void stayAwake();  // call while something is worth watching
void toggleQuiet();
void showDevices();
void showPairing();
void showFriends();  // looks for other owls nearby
void typeText(const char* title, const String& initial, int limit, void (*done)(const String&), bool code = false);

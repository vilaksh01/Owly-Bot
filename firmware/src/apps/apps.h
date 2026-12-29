// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Sumit (vilaksh01)
// Every screen is an app. The shell (ui.cpp) owns navigation, the header, the three circles,
// overlays and sleep; an app only draws itself and reacts.
#pragma once
#include <Arduino.h>
#include <lvgl.h>

enum Page : uint8_t { HOME, APPS, INBOX, AGENTS, REMOTE, RECORDER, FILES, PET, PLAY, SETTINGS, CALC, FOCUS, SCRIPTS, WIFI, APPRUN, CLOCKAPP, TODO, NOTES, SPEND, WEATHER, CARDS, TORCHLIGHT,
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
};
extern const App homeApp, appsApp, inboxApp, agentsApp, remoteApp, recorderApp, filesApp, petApp, playApp,
    settingsApp, calcApp, focusApp, scriptsApp, wifiApp, runnerApp, clockApp,
    todoApp, notesApp, spendApp, weatherApp, cardsApp, torchApp;

// ---- what the shell offers to apps ----
void openPage(Page page);
void filesShow(const String& path);  // open Files on this file, on the card
void goBack();
void rebuildPage(int scroll = -1);  // redraw on the next pass, at the same scroll position or at this one
int pageScroll();  // how far the page's list is scrolled
bool appsLifting();  // an icon is being dragged on the Apps screen: swipes are not for the page
bool appsBubbles();  // the Apps screen is a cloud, which the finger moves (ui/bubble_view.h)
int currentPage();
void stayAwake();
void toggleQuiet();
void showDevices();
void showPairing();
void typeText(const char* title, const String& initial, int limit, void (*done)(const String&), bool code = false);
int batteryPercent();
bool cableIn();

// ---- one app asking another ----
const char* launcherName(int choice);  // what a Home spot can hold
int launcherCount();
void filesPlayRecording(const String& path);  // open the recorder on this file
void settingsOpenClock();  // Date and time > Set by hand
void agentsOpenDeck();  // the shortcut tiles
void runnerOpen(const String& file);  // start a card app from /owly/apps
String appTitle(const String& file);
void runnerPoll(bool screenOn);
